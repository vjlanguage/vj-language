/**
 * VJ Language WASM Example: Hello World
 * 
 * This example demonstrates generating a WASM module that can print
 * "Hello, World!" using WASI fd_write.
 * 
 * Compile: zig build example-wasm-hello
 * Run with wasmtime: wasmtime examples/wasm/hello.wasm
 */

#include "vj/wasm.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    printf("VJ WASM Hello World Example\n");
    printf("===========================\n\n");
    
    // Create WASM module
    WasmModule* module = wasm_module_create();
    if (!module) {
        fprintf(stderr, "Failed to create WASM module\n");
        return 1;
    }
    
    // Add memory (1 page = 64KB)
    wasm_module_add_memory(module, 1, 0, false);
    
    // Add WASI imports
    WasmConfig config = wasm_config_default();
    wasm_add_wasi_imports(module, &config);
    
    // Add "Hello, World!\n" string as data segment at offset 8
    const char* hello = "Hello, World!\n";
    uint32_t hello_offset = wasm_module_add_data(module, 
                                                   (const uint8_t*)hello, 
                                                   strlen(hello));
    
    // Create iovec structure at memory offset 0:
    // iovec { buf_ptr: i32, buf_len: i32 }
    // We'll initialize this in the _start function
    
    // Create type for fd_write: (fd: i32, iovs: i32, iovs_len: i32, nwritten: i32) -> i32
    // This type is already added by wasm_add_wasi_imports
    
    // Create type for _start: () -> void
    uint32_t start_type = wasm_module_add_type(module, NULL, 0, NULL, 0);
    
    // Create _start function
    WasmFunction* start_func = wasm_module_add_function(module, "_start", start_type);
    
    // Generate _start code:
    // 1. Store iovec at memory[0]: { buf_ptr: hello_offset, buf_len: hello_len }
    // 2. Call fd_write(1, 0, 1, 24)  // stdout, iovec_ptr, iovec_count, nwritten_ptr
    // 3. Call proc_exit(0)
    
    WasmCodeBuffer* code = wasm_code_buffer_create(128);
    
    // Store buf_ptr (hello_offset) at memory[0]
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_u(code, 0);  // address 0
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_u(code, hello_offset);  // value = string offset
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_STORE);
    wasm_code_buffer_emit_byte(code, 2);  // alignment
    wasm_code_buffer_emit_byte(code, 0);  // offset
    
    // Store buf_len (strlen) at memory[4]
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_u(code, 4);  // address 4
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_u(code, (uint32_t)strlen(hello));  // value = string length
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_STORE);
    wasm_code_buffer_emit_byte(code, 2);  // alignment
    wasm_code_buffer_emit_byte(code, 0);  // offset
    
    // Call fd_write(1, 0, 1, 24)
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_u(code, 1);   // fd = 1 (stdout)
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_u(code, 0);   // iovs = 0 (iovec array at memory 0)
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_u(code, 1);   // iovs_len = 1 (one iovec)
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_u(code, 24);  // nwritten at memory 24
    wasm_code_buffer_emit_byte(code, WASM_OP_CALL);
    wasm_code_buffer_emit_leb128_u(code, 0);   // call function 0 (fd_write import)
    wasm_code_buffer_emit_byte(code, WASM_OP_DROP);  // ignore return value
    
    // Call proc_exit(0)
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_u(code, 0);   // exit code 0
    wasm_code_buffer_emit_byte(code, WASM_OP_CALL);
    wasm_code_buffer_emit_leb128_u(code, 3);   // call function 3 (proc_exit import)
    
    wasm_code_buffer_emit_byte(code, WASM_OP_END);
    
    start_func->code = code->data;
    start_func->code_size = code->size;
    code->data = NULL;
    wasm_code_buffer_destroy(code);
    
    // Export _start and memory
    wasm_module_add_export(module, "_start", WASM_EXTERNAL_FUNC, start_func->func_index);
    wasm_module_add_export(module, "memory", WASM_EXTERNAL_MEMORY, 0);
    
    // Generate WAT (text format)
    char* wat = NULL;
    size_t wat_size = 0;
    if (wasm_emit_text(module, &wat, &wat_size)) {
        printf("Generated WAT:\n");
        printf("==============\n");
        printf("%s\n", wat);
        
        // Save WAT file
        FILE* wat_file = fopen("examples/wasm/hello.wat", "w");
        if (wat_file) {
            fwrite(wat, 1, wat_size, wat_file);
            fclose(wat_file);
            printf("Saved: examples/wasm/hello.wat\n");
        }
        free(wat);
    }
    
    // Generate WASM binary
    if (wasm_emit_binary_file(module, "examples/wasm/hello.wasm")) {
        printf("Saved: examples/wasm/hello.wasm\n");
        printf("\nTo run: wasmtime examples/wasm/hello.wasm\n");
    } else {
        fprintf(stderr, "Failed to write WASM binary\n");
    }
    
    wasm_module_destroy(module);
    return 0;
}
