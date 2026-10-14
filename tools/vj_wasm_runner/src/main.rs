/// vj_wasm_runner — Minimal wasm host for VJ-compiled modules.
///
/// Provides the `env` imports expected by VJ wasm output:
///   vj_rt_object_new(field_count: i64) -> i64
///   vj_rt_object_set_field(handle: i64, idx: i64, value: i64) -> i64
///   vj_rt_object_get_field(handle: i64, idx: i64) -> i64
///   vj_int_to_str(n: i64) -> i64
///   vj_string_concat(a: i64, b: i64) -> i64
///   printf(fmt: i64, arg: i64) -> i64
///
/// Usage:  vj_wasm_runner <file.wasm>

use std::{collections::HashMap, env, fs, io::Write, process, sync::{Mutex, OnceLock}};
use wasmer::{Function, FunctionEnv, FunctionEnvMut, Instance, Memory, Module, Store, Type, Value};

fn debug_enabled() -> bool {
    matches!(env::var("VJ_WASM_DEBUG").as_deref(), Ok("1") | Ok("true") | Ok("yes"))
}

// ---- VJ dynamic object (heap-allocated, referenced by raw pointer cast to i64) ----

struct VjObject {
    fields: Vec<i64>,
}

struct StringPool {
    next_id: i32,
    by_id: HashMap<i32, String>,
}

impl StringPool {
    fn new() -> Self {
        Self {
            next_id: 1,
            by_id: HashMap::new(),
        }
    }

    fn intern(&mut self, s: String) -> i32 {
        let id = self.next_id;
        self.next_id = self.next_id.saturating_add(1);
        self.by_id.insert(id, s);
        id
    }

    fn get(&self, id: i32) -> Option<&str> {
        self.by_id.get(&id).map(String::as_str)
    }
}

static STRING_POOL: OnceLock<Mutex<StringPool>> = OnceLock::new();

fn string_pool() -> &'static Mutex<StringPool> {
    STRING_POOL.get_or_init(|| Mutex::new(StringPool::new()))
}

fn read_cstr_from_memory(env: &FunctionEnvMut<Env>, ptr: i32) -> Option<String> {
    if ptr <= 0 {
        return None;
    }
    let mem = env.data().memory.clone()?;
    let view = mem.view(env);
    let mut out = Vec::new();
    let mut p = ptr as u64;
    loop {
        let b = view.read_u8(p).ok()?;
        if b == 0 {
            break;
        }
        out.push(b);
        p = p.saturating_add(1);
    }
    Some(String::from_utf8_lossy(&out).to_string())
}

fn resolve_string_arg(env: &FunctionEnvMut<Env>, ptr: i32) -> String {
    if ptr == 0 {
        return String::new();
    }
    {
        let pool = string_pool().lock().expect("string pool lock poisoned");
        if let Some(s) = pool.get(ptr) {
            return s.to_string();
        }
    }

    // Some VJ wasm paths pass a pointer to a small wrapper object in wasm memory
    // whose first 4 bytes are a string-handle id returned by host string functions.
    if let Some(mem) = env.data().memory.clone() {
        let view = mem.view(env);
        let b0 = view.read_u8(ptr as u64).ok();
        let b1 = view.read_u8(ptr as u64 + 1).ok();
        let b2 = view.read_u8(ptr as u64 + 2).ok();
        let b3 = view.read_u8(ptr as u64 + 3).ok();
        if let (Some(b0), Some(b1), Some(b2), Some(b3)) = (b0, b1, b2, b3) {
            let id = u32::from_le_bytes([b0, b1, b2, b3]) as i32;
            let pool = string_pool().lock().expect("string pool lock poisoned");
            if let Some(s) = pool.get(id) {
                return s.to_string();
            }
        }
    }

    read_cstr_from_memory(env, ptr).unwrap_or_default()
}

const MAGIC: u32 = 0x564A_4F42;

#[repr(C)]
struct VjObjHeader {
    magic: u32,
    ptr:   *mut VjObject,
}

fn obj_new(field_count: i64) -> i64 {
    if debug_enabled() {
        eprintln!("[host] obj_new({})", field_count);
    }
    let n = if field_count < 0 { 0 } else { field_count as usize };
    let obj = Box::new(VjObject { fields: vec![0i64; n] });
    let raw = Box::into_raw(obj);
    let hdr = Box::new(VjObjHeader { magic: MAGIC, ptr: raw });
    let p = Box::into_raw(hdr) as i64;
    p
}

unsafe fn obj_ptr(h: i64) -> Option<&'static mut VjObject> {
    if h == 0 { return None; }
    let hdr = &*(h as *const VjObjHeader);
    if hdr.magic != MAGIC { return None; }
    Some(&mut *hdr.ptr)
}

fn obj_get(h: i64, idx: i64) -> i64 {
    if debug_enabled() {
        eprintln!("[host] obj_get({}, {})", h, idx);
    }
    if idx < 0 { return 0; }
    unsafe { obj_ptr(h) }
        .and_then(|o| o.fields.get(idx as usize).copied())
        .unwrap_or(0)
}

fn obj_set(h: i64, idx: i64, val: i64) -> i64 {
    if debug_enabled() {
        eprintln!("[host] obj_set({}, {}, {})", h, idx, val);
    }
    if idx < 0 { return h; }
    if let Some(o) = unsafe { obj_ptr(h) } {
        let idx = idx as usize;
        if idx >= o.fields.len() { o.fields.resize(idx + 1, 0); }
        o.fields[idx] = val;
    }
    h
}

fn int_to_str(_env: FunctionEnvMut<Env>, n: i64) -> i32 {
    if debug_enabled() {
        eprintln!("[host] int_to_str({})", n);
    }
    let s = format!("{}", n);
    let mut pool = string_pool().lock().expect("string pool lock poisoned");
    pool.intern(s)
}

fn string_concat(env: FunctionEnvMut<Env>, a: i32, b: i32) -> i32 {
    if debug_enabled() {
        eprintln!("[host] string_concat({}, {})", a, b);
    }
    let sa = resolve_string_arg(&env, a);
    let sb = resolve_string_arg(&env, b);
    let out = format!("{}{}", sa, sb);
    let mut pool = string_pool().lock().expect("string pool lock poisoned");
    pool.intern(out)
}

// ---- host env for memory access (printf) ----

#[derive(Clone)]
struct Env {
    memory: Option<Memory>,
}

fn host_printf(env: FunctionEnvMut<Env>, fmt_ptr: i32, arg: i32) -> i32 {
    if debug_enabled() {
        eprintln!("[host] printf({}, {})", fmt_ptr, arg);
    }
    let mem = match env.data().memory.clone() {
        Some(m) => m,
        None    => { print!("{}", arg); return 1; }
    };
    let view = mem.view(&env);
    let offset = fmt_ptr as u64;
    // Read null-terminated format string from wasm memory
    let mut fmt_bytes = Vec::new();
    let mut i = offset;
    loop {
        let b: u8 = match view.read_u8(i) { Ok(v) => v, Err(_) => break };
        if b == 0 { break; }
        fmt_bytes.push(b);
        i += 1;
    }
    let fmt_from_mem = String::from_utf8_lossy(&fmt_bytes).to_string();
    let fmt_str = if fmt_from_mem.is_empty() {
        let pool = string_pool().lock().expect("string pool lock poisoned");
        pool.get(fmt_ptr).unwrap_or("").to_string()
    } else {
        fmt_from_mem
    };
    if debug_enabled() {
        eprintln!("[host] printf fmt='{}'", fmt_str.replace('\n', "\\n"));
    }
    // Simple dispatch: %s → string pointer, anything else → integer
    if fmt_str.contains("%s") {
        let s = if arg == 0 {
            "(null)".to_string()
        } else {
            resolve_string_arg(&env, arg)
        };
        if debug_enabled() {
            eprintln!("[host] printf s='{}'", s.replace('\n', "\\n"));
        }
        let out = fmt_str.replacen("%s", &s, 1);
        print!("{}", out);
    } else {
        let arg64 = arg as i64;
        if debug_enabled() {
            eprintln!("[host] printf int={}", arg64);
        }
        let out = fmt_str
            .replace("%lld", &arg64.to_string())
            .replace("%ld",  &arg64.to_string())
            .replace("%d",   &arg.to_string())
            .replace("%i",   &arg.to_string());
        print!("{}", out);
    }
    1
}

fn main() {
    let args: Vec<String> = env::args().collect();
    if args.len() < 2 {
        eprintln!("Usage: {} <file.wasm>", args[0]);
        process::exit(1);
    }
    let wasm_bytes = match fs::read(&args[1]) {
        Ok(b) => b,
        Err(e) => { eprintln!("Cannot read {}: {}", args[1], e); process::exit(1); }
    };

    let mut store  = Store::default();
    let module = match Module::new(&store, &wasm_bytes) {
        Ok(m) => m,
        Err(e) => { eprintln!("Module compile error: {}", e); process::exit(1); }
    };

    let env_data = Env { memory: None };
    let fenv = FunctionEnv::new(&mut store, env_data);

    // Build import object based on what the module actually needs
    let mut import_map: HashMap<String, wasmer::Extern> = HashMap::new();
    for import in module.imports() {
        if import.module() != "env" { continue; }
        let name = import.name().to_string();
        let ext = match name.as_str() {
            "vj_rt_object_new" => {
                wasmer::Extern::Function(Function::new_typed(&mut store, obj_new))
            }
            "vj_rt_object_get_field" => {
                wasmer::Extern::Function(Function::new_typed(&mut store, obj_get))
            }
            "vj_rt_object_set_field" => {
                wasmer::Extern::Function(Function::new_typed(&mut store, obj_set))
            }
            "vj_int_to_str" => {
                wasmer::Extern::Function(Function::new_typed_with_env(&mut store, &fenv, int_to_str))
            }
            "vj_string_concat" => {
                wasmer::Extern::Function(Function::new_typed_with_env(&mut store, &fenv, string_concat))
            }
            "printf" => {
                wasmer::Extern::Function(Function::new_typed_with_env(&mut store, &fenv, host_printf))
            }
            other => {
                eprintln!("Warning: unhandled env import '{}' — skipping", other);
                continue;
            }
        };
        import_map.insert(name, ext);
    }

    // Build wasmer imports! macro from map
    let mut import_obj = wasmer::Imports::new();
    for (name, ext) in &import_map {
        import_obj.define("env", name, ext.clone());
    }

    let instance = match Instance::new(&mut store, &module, &import_obj) {
        Ok(i) => i,
        Err(e) => { eprintln!("Instantiation error: {}", e); process::exit(1); }
    };

    // Bind memory (needed for printf)
    if let Ok(mem) = instance.exports.get_memory("memory") {
        fenv.as_mut(&mut store).memory = Some(mem.clone());
    }

    // Prefer C ABI main(argc, argv), then fallback to no-arg entrypoints.
    let start = instance.exports.get_function("main")
        .or_else(|_| instance.exports.get_function("__original_main"))
        .or_else(|_| instance.exports.get_function("_start"));

    match start {
        Ok(f) => {
            let call_res = match f.ty(&store).params().as_ref() {
                [] => f.call(&mut store, &[]),
                [Type::I32, Type::I32] => f.call(&mut store, &[Value::I32(0), Value::I32(0)]),
                _ => Err(wasmer::RuntimeError::new("Unsupported entrypoint signature")),
            };
            if let Err(e) = call_res {
                eprintln!("Runtime error: {}", e);
                process::exit(1);
            }
            let _ = std::io::stdout().flush();
        }
        Err(_) => {
            eprintln!("No _start/main export found in wasm module");
            process::exit(1);
        }
    }
}
