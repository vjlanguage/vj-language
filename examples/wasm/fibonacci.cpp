/**
 * VJ Language WASM Example: Fibonacci Calculator
 * 
 * This example demonstrates generating a WASM module with an exported
 * fibonacci function that can be called from JavaScript.
 * 
 * Compile: zig build example-wasm-fib
 */

#include "vj/wasm.hpp"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    printf("VJ WASM Fibonacci Example\n");
    printf("=========================\n\n");
    
    // Create WASM module
    WasmModule* module = wasm_module_create();
    if (!module) {
        fprintf(stderr, "Failed to create WASM module\n");
        return 1;
    }
    
    // Create type for fib: (n: i32) -> i32
    WasmValueType param = WASM_TYPE_I32;
    WasmValueType result = WASM_TYPE_I32;
    uint32_t fib_type = wasm_module_add_type(module, &param, 1, &result, 1);
    
    // Create fib function
    WasmFunction* fib = wasm_module_add_function(module, "fib", fib_type);
    fib->local_count = 0;  // No locals needed
    
    // Generate fib code (recursive):
    // if (n <= 1) return n
    // else return fib(n-1) + fib(n-2)
    
    WasmCodeBuffer* code = wasm_code_buffer_create(64);
    
    // local.get 0 (n)
    wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
    wasm_code_buffer_emit_leb128_u(code, 0);
    
    // i32.const 2
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_u(code, 2);
    
    // i32.lt_s
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_LT_S);
    
    // if (result i32)
    wasm_code_buffer_emit_byte(code, WASM_OP_IF);
    wasm_code_buffer_emit_byte(code, WASM_TYPE_I32);  // block type = i32
    
    // then: return n
    wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
    wasm_code_buffer_emit_leb128_u(code, 0);
    
    // else
    wasm_code_buffer_emit_byte(code, WASM_OP_ELSE);
    
    // fib(n-1)
    wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
    wasm_code_buffer_emit_leb128_u(code, 0);
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_u(code, 1);
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_SUB);
    wasm_code_buffer_emit_byte(code, WASM_OP_CALL);
    wasm_code_buffer_emit_leb128_u(code, 0);  // function index 0 (fib itself)
    
    // fib(n-2)
    wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
    wasm_code_buffer_emit_leb128_u(code, 0);
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_u(code, 2);
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_SUB);
    wasm_code_buffer_emit_byte(code, WASM_OP_CALL);
    wasm_code_buffer_emit_leb128_u(code, 0);  // function index 0 (fib itself)
    
    // add them
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_ADD);
    
    // end if
    wasm_code_buffer_emit_byte(code, WASM_OP_END);
    
    // end function
    wasm_code_buffer_emit_byte(code, WASM_OP_END);
    
    fib->code = code->data;
    fib->code_size = code->size;
    code->data = NULL;
    wasm_code_buffer_destroy(code);
    
    // Export fib function
    wasm_module_add_export(module, "fib", WASM_EXTERNAL_FUNC, fib->func_index);
    
    // Generate WAT (text format)
    char* wat = NULL;
    size_t wat_size = 0;
    if (wasm_emit_text(module, &wat, &wat_size)) {
        printf("Generated WAT:\n");
        printf("==============\n");
        printf("%s\n", wat);
        
        // Save WAT file
        FILE* wat_file = fopen("examples/wasm/fib.wat", "w");
        if (wat_file) {
            fwrite(wat, 1, wat_size, wat_file);
            fclose(wat_file);
            printf("Saved: examples/wasm/fib.wat\n");
        }
        free(wat);
    }
    
    // Generate WASM binary
    if (wasm_emit_binary_file(module, "examples/wasm/fib.wasm")) {
        printf("Saved: examples/wasm/fib.wasm\n");
    } else {
        fprintf(stderr, "Failed to write WASM binary\n");
    }
    
    wasm_module_destroy(module);
    
    printf("\nTo use in JavaScript:\n");
    printf("---------------------\n");
    printf("const wasm = await WebAssembly.instantiateStreaming(fetch('fib.wasm'));\n");
    printf("console.log(wasm.instance.exports.fib(10));  // 55\n");
    
    return 0;
}
