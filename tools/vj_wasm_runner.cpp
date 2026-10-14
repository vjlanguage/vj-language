/*
 * vj_wasm_runner.c — Minimal wasm host runner for VJ compiled modules.
 *
 * Provides the `env` imports expected by VJ-compiled wasm:
 *   vj_rt_object_new(field_count: i64) -> i64
 *   vj_rt_object_set_field(handle: i64, idx: i64, value: i64) -> i64
 *   vj_rt_object_get_field(handle: i64, idx: i64) -> i64
 *   vj_int_to_str(n: i64) -> i64          (returns ptr into host heap as i64)
 *   vj_string_concat(a: i64, b: i64) -> i64
 *   printf(fmt_ptr: i32, ...) -> i32       (one-arg form used by VJ)
 *
 * Build (after wasmer C API is built):
 *   cc tools/vj_wasm_runner.c \
 *      -I src/vendor/wasm-runtimes/wasmer/lib/c-api \
 *      -L src/vendor/wasm-runtimes/wasmer/target/release \
 *      -lwasmer \
 *      -Wl,-rpath,@executable_path/src/vendor/wasm-runtimes/wasmer/target/release \
 *      -o tools/vj_wasm_runner
 *
 * Usage:
 *   ./tools/vj_wasm_runner a.wasm
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>

/* Wasmer C API */
#include "wasmer.h"

/* ---- VJ runtime implemented on the host side ---- */

typedef struct {
    uint32_t magic;
    int64_t  field_count;
    int64_t  capacity;
    int64_t* fields;
} VjDynObject;

#define VJ_DYN_MAGIC 0x564A4F42u

static VjDynObject* obj_ptr(int64_t h) {
    if (!h) return nullptr;
    VjDynObject* o = (VjDynObject*)(uintptr_t)h;
    return (o->magic == VJ_DYN_MAGIC) ? o : nullptr;
}

static int64_t host_object_new(int64_t n) {
    if (n < 0) n = 0;
    VjDynObject* o = static_cast<VjDynObject*>(malloc(sizeof(VjDynObject)));
    if (!o) return 0;
    o->magic       = VJ_DYN_MAGIC;
    o->field_count = n;
    o->capacity    = n > 0 ? n : 1;
    o->fields = static_cast<decltype(o->fields)>(calloc((size_t)o->capacity, sizeof(int64_t)));
    if (!o->fields) { free(o); return 0; }
    return (int64_t)(uintptr_t)o;
}

static int64_t host_object_get(int64_t h, int64_t idx) {
    VjDynObject* o = obj_ptr(h);
    if (!o || idx < 0 || idx >= o->field_count) return 0;
    return o->fields[idx];
}

static int64_t host_object_set(int64_t h, int64_t idx, int64_t val) {
    VjDynObject* o = obj_ptr(h);
    if (!o || idx < 0) return h;
    if (idx >= o->capacity) {
        int64_t nc = o->capacity;
        while (nc <= idx) { if (nc > INT64_MAX/2) return h; nc *= 2; }
        if ((uint64_t)nc > (uint64_t)(SIZE_MAX / sizeof(int64_t))) return h;
        int64_t* r = static_cast<int64_t*>(realloc(o->fields, (size_t)nc * sizeof(int64_t)));
        if (!r) return h;
        for (int64_t i = o->capacity; i < nc; i++) r[i] = 0;
        o->fields = r; o->capacity = nc;
    }
    if (idx >= o->field_count) {
        for (int64_t i = o->field_count; i <= idx; i++) o->fields[i] = 0;
        o->field_count = idx + 1;
    }
    o->fields[idx] = val;
    return h;
}

static int64_t host_int_to_str(int64_t n) {
    char* s = static_cast<char*>(malloc(32));
    if (!s) return 0;
    snprintf(s, 32, "%lld", (long long)n);
    return (int64_t)(uintptr_t)s;
}

static int64_t host_string_concat(int64_t a, int64_t b) {
    const char* sa = a ? (const char*)(uintptr_t)a : "";
    const char* sb = b ? (const char*)(uintptr_t)b : "";
    size_t la = strlen(sa), lb = strlen(sb);
    char* out = static_cast<char*>(malloc(la + lb + 1));
    if (!out) return 0;
    memcpy(out, sa, la);
    memcpy(out + la, sb, lb);
    out[la + lb] = '\0';
    return (int64_t)(uintptr_t)out;
}

/* printf stub — VJ emits printf(fmt_ptr, value) where fmt_ptr is i32 offset
 * into wasm linear memory.  We map it to the host via the wasm_memory. */
static wasm_memory_t* g_wasm_memory = nullptr;

static int64_t host_printf(int64_t fmt_ptr, int64_t arg) {
    if (!g_wasm_memory) return 0;
    byte_t* base = wasm_memory_data(g_wasm_memory);
    size_t  size = wasm_memory_data_size(g_wasm_memory);
    if ((uint64_t)fmt_ptr >= size) return 0;
    const char* fmt = (const char*)(base + (uint32_t)fmt_ptr);
    /* Simple: treat arg as i64 if fmt contains %lld/%d, as ptr if %s */
    if (strstr(fmt, "%s")) {
        const char* s = arg ? (const char*)(uintptr_t)arg : "(null)";
        return (int64_t)printf(fmt, s);
    }
    return (int64_t)printf(fmt, (long long)arg);
}

/* ---- wasm_func_callback_t wrappers ---- */

#define WRAP1(fn, name_str) \
    static wasm_trap_t* cb_##fn(const wasm_val_vec_t* args, wasm_val_vec_t* res) { \
        res->data[0].kind = WASM_I64; \
        res->data[0].of.i64 = fn(args->data[0].of.i64); \
        return nullptr; \
    }

#define WRAP2(fn, name_str) \
    static wasm_trap_t* cb_##fn(const wasm_val_vec_t* args, wasm_val_vec_t* res) { \
        res->data[0].kind = WASM_I64; \
        res->data[0].of.i64 = fn(args->data[0].of.i64, args->data[1].of.i64); \
        return nullptr; \
    }

#define WRAP3(fn, name_str) \
    static wasm_trap_t* cb_##fn(const wasm_val_vec_t* args, wasm_val_vec_t* res) { \
        res->data[0].kind = WASM_I64; \
        res->data[0].of.i64 = fn(args->data[0].of.i64, args->data[1].of.i64, args->data[2].of.i64); \
        return nullptr; \
    }

WRAP1(host_object_new,  "vj_rt_object_new")
WRAP1(host_int_to_str,  "vj_int_to_str")
WRAP2(host_object_get,  "vj_rt_object_get_field")
WRAP2(host_string_concat,"vj_string_concat")
WRAP2(host_printf,      "printf")
WRAP3(host_object_set,  "vj_rt_object_set_field")

/* ---- helpers to create i64->i64 and i64,i64->i64 func types ---- */

static wasm_functype_t* make_i64_to_i64(wasm_engine_t* UNUSED) {
    wasm_valtype_t* p = wasm_valtype_new(WASM_I64);
    wasm_valtype_t* r = wasm_valtype_new(WASM_I64);
    wasm_valtype_vec_t params, results;
    wasm_valtype_vec_new(&params,  1, &p);
    wasm_valtype_vec_new(&results, 1, &r);
    return wasm_functype_new(&params, &results);
}
static wasm_functype_t* make_ii64_to_i64(void) {
    wasm_valtype_t* p[2] = { wasm_valtype_new(WASM_I64), wasm_valtype_new(WASM_I64) };
    wasm_valtype_t* r    = wasm_valtype_new(WASM_I64);
    wasm_valtype_vec_t params, results;
    wasm_valtype_vec_new(&params,  2, p);
    wasm_valtype_vec_new(&results, 1, &r);
    return wasm_functype_new(&params, &results);
}
static wasm_functype_t* make_iii64_to_i64(void) {
    wasm_valtype_t* p[3] = { wasm_valtype_new(WASM_I64), wasm_valtype_new(WASM_I64), wasm_valtype_new(WASM_I64) };
    wasm_valtype_t* r    = wasm_valtype_new(WASM_I64);
    wasm_valtype_vec_t params, results;
    wasm_valtype_vec_new(&params,  3, p);
    wasm_valtype_vec_new(&results, 1, &r);
    return wasm_functype_new(&params, &results);
}

/* ---- main ---- */

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "Usage: %s <file.wasm>\n", argv[0]); return 1; }
    const char* wasm_path = argv[1];

    /* Load wasm bytes */
    FILE* f = fopen(wasm_path, "rb");
    if (!f) { perror(wasm_path); return 1; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    wasm_byte_vec_t wasm_bytes;
    wasm_byte_vec_new_uninitialized(&wasm_bytes, (size_t)sz);
    fread(wasm_bytes.data, 1, (size_t)sz, f);
    fclose(f);

    wasm_engine_t*    engine  = wasm_engine_new();
    wasm_store_t*     store   = wasm_store_new(engine);
    wasm_module_t*    mod     = wasm_module_new(store, &wasm_bytes);
    if (!mod) { fprintf(stderr, "wasm_module_new failed\n"); return 1; }
    wasm_byte_vec_delete(&wasm_bytes);

    /* Build import list matching what the module expects */
    wasm_importtype_vec_t import_types;
    wasm_module_imports(mod, &import_types);
    size_t nimports = import_types.size;

    wasm_extern_vec_t imports;
    wasm_extern_vec_new_uninitialized(&imports, nimports);

    for (size_t i = 0; i < nimports; i++) {
        const wasm_name_t* nm = wasm_importtype_name(import_types.data[i]);
        char name[128] = {};
        size_t copy_len = nm->size < sizeof(name)-1 ? nm->size : sizeof(name)-1;
        memcpy(name, nm->data, copy_len);

        wasm_func_t* fn = nullptr;

#define MAKE1(sym) do { wasm_functype_t* ft = make_i64_to_i64(engine); fn = wasm_func_new(store, ft, cb_##sym); wasm_functype_delete(ft); } while(0)
#define MAKE2(sym) do { wasm_functype_t* ft = make_ii64_to_i64(); fn = wasm_func_new(store, ft, cb_##sym); wasm_functype_delete(ft); } while(0)
#define MAKE3(sym) do { wasm_functype_t* ft = make_iii64_to_i64(); fn = wasm_func_new(store, ft, cb_##sym); wasm_functype_delete(ft); } while(0)

        if (strcmp(name, "vj_rt_object_new")    == 0) { MAKE1(host_object_new); }
        else if (strcmp(name, "vj_rt_object_get_field") == 0) { MAKE2(host_object_get); }
        else if (strcmp(name, "vj_rt_object_set_field") == 0) { MAKE3(host_object_set); }
        else if (strcmp(name, "vj_int_to_str")   == 0) { MAKE1(host_int_to_str); }
        else if (strcmp(name, "vj_string_concat") == 0) { MAKE2(host_string_concat); }
        else if (strcmp(name, "printf")           == 0) { MAKE2(host_printf); }
        else {
            fprintf(stderr, "Warning: unknown import '%s' — stubbing with null\n", name);
        }

        imports.data[i] = fn ? wasm_func_as_extern(fn) : nullptr;
    }
    wasm_importtype_vec_delete(&import_types);

    wasm_trap_t* trap = nullptr;
    wasm_instance_t* instance = wasm_instance_new(store, mod, &imports, &trap);
    if (!instance) {
        if (trap) {
            wasm_message_t msg;
            wasm_trap_message(trap, &msg);
            fprintf(stderr, "Instantiation trap: %.*s\n", (int)msg.size, msg.data);
            wasm_byte_vec_delete(&msg);
            wasm_trap_delete(trap);
        } else {
            fprintf(stderr, "wasm_instance_new failed\n");
        }
        return 1;
    }

    /* Grab wasm memory export for printf */
    wasm_exporttype_vec_t export_types;
    wasm_module_exports(mod, &export_types);
    wasm_extern_vec_t exports;
    wasm_instance_exports(instance, &exports);
    for (size_t i = 0; i < exports.size && i < export_types.size; i++) {
        const wasm_name_t* en = wasm_exporttype_name(export_types.data[i]);
        if (en->size == 6 && memcmp(en->data, "memory", 6) == 0) {
            g_wasm_memory = wasm_extern_as_memory(exports.data[i]);
            break;
        }
    }
    wasm_exporttype_vec_delete(&export_types);

    /* Find and call _start or main */
    wasm_func_t* start_fn = nullptr;
    wasm_exporttype_vec_t etypes2;
    wasm_module_exports(mod, &etypes2);
    for (size_t i = 0; i < exports.size && i < etypes2.size; i++) {
        const wasm_name_t* en = wasm_exporttype_name(etypes2.data[i]);
        bool is_start = (en->size == 6  && memcmp(en->data, "_start", 6) == 0) ||
                        (en->size == 4  && memcmp(en->data, "main",   4) == 0);
        if (is_start) {
            start_fn = wasm_extern_as_func(exports.data[i]);
            break;
        }
    }
    wasm_exporttype_vec_delete(&etypes2);

    if (!start_fn) { fprintf(stderr, "No _start/main export found\n"); return 1; }

    wasm_val_vec_t call_args, call_res;
    wasm_val_vec_new_empty(&call_args);
    wasm_val_vec_new_empty(&call_res);
    trap = wasm_func_call(start_fn, &call_args, &call_res);
    if (trap) {
        wasm_message_t msg;
        wasm_trap_message(trap, &msg);
        fprintf(stderr, "Trap: %.*s\n", (int)msg.size, msg.data);
        wasm_byte_vec_delete(&msg);
        wasm_trap_delete(trap);
        return 1;
    }

    wasm_extern_vec_delete(&exports);
    wasm_instance_delete(instance);
    wasm_module_delete(mod);
    wasm_store_delete(store);
    wasm_engine_delete(engine);
    return 0;
}
