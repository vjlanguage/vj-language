/**
 * @file bench_dispatch.cpp
 * @brief Compare computed-goto vs switch opcode dispatch (Week 16 Day 78).
 */

extern "C" {
#include "vj/benchmark.hpp"
}


#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

enum {
    OP_NOP = 0,
    OP_ADD_IMM = 1,
    OP_INC_ACC = 2,
    OP_COUNT
};

#define CODE_LEN 256

typedef struct {
    uint8_t code[CODE_LEN];
    int inner_loops;
} DispatchCtx;

static int run_computed_goto(const uint8_t* code, size_t len, int inner_loops) {
#if defined(__GNUC__) || defined(__clang__)
    static void* dispatch_table[OP_COUNT] = {
        &&lbl_nop,
        &&lbl_add_imm,
        &&lbl_inc_acc,
    };

    int acc = 0;
    for (int loop = 0; loop < inner_loops; loop++) {
        const uint8_t* ip = code;
        const uint8_t* end = code + len;
        if (ip >= end) {
            continue;
        }

        goto* dispatch_table[*ip];

        for (;;) {
        lbl_nop:
            ip++;
            if (ip >= end) {
                break;
            }
            goto* dispatch_table[*ip];

        lbl_add_imm:
            if (ip + 1 >= end) {
                break;
            }
            acc += (int)ip[1];
            ip += 2;
            if (ip >= end) {
                break;
            }
            goto* dispatch_table[*ip];

        lbl_inc_acc:
            acc++;
            ip++;
            if (ip >= end) {
                break;
            }
            goto* dispatch_table[*ip];
        }
    }
    return acc;
#else
    (void)code;
    (void)len;
    (void)inner_loops;
    return 0;
#endif
}

static int run_switch_dispatch(const uint8_t* code, size_t len, int inner_loops) {
    int acc = 0;

    for (int loop = 0; loop < inner_loops; loop++) {
        const uint8_t* ip = code;
        const uint8_t* end = code + len;

        while (ip < end) {
            uint8_t op = *ip++;
            switch (op) {
                case OP_NOP:
                    break;
                case OP_ADD_IMM:
                    if (ip >= end) {
                        goto done_switch;
                    }
                    acc += (int)*ip++;
                    break;
                case OP_INC_ACC:
                    acc++;
                    break;
                default:
                    goto done_switch;
            }
        }
    done_switch:
        ;
    }

    return acc;
}

static void init_code(DispatchCtx* ctx) {
    for (size_t i = 0; i < CODE_LEN;) {
        switch (i % 6) {
            case 0:
            case 3:
                ctx->code[i++] = OP_NOP;
                break;
            case 1:
            case 4:
                ctx->code[i++] = OP_ADD_IMM;
                ctx->code[i++] = (uint8_t)((i * 7) & 0xFF);
                break;
            default:
                ctx->code[i++] = OP_INC_ACC;
                break;
        }
    }
    ctx->inner_loops = 200;
}

static void bench_computed_goto(void* userdata) {
    DispatchCtx* ctx = (DispatchCtx*)userdata;
    int acc = run_computed_goto(ctx->code, CODE_LEN, ctx->inner_loops);
    VJ_BENCH_KEEP(acc);
}

static void bench_switch_dispatch(void* userdata) {
    DispatchCtx* ctx = (DispatchCtx*)userdata;
    int acc = run_switch_dispatch(ctx->code, CODE_LEN, ctx->inner_loops);
    VJ_BENCH_KEEP(acc);
}

int main(int argc, char** argv) {
    size_t iterations = 100;
    const char* format = "text";
    const char* output_file = nullptr;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
            iterations = (size_t)atoi(argv[++i]);
        } else if (strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            format = argv[++i];
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            output_file = argv[++i];
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [-i N] [-f text|json] [-o FILE]\n", argv[0]);
            return 0;
        }
    }

    DispatchCtx ctx;
    init_code(&ctx);

    VJBenchmark* bench = vj_benchmark_create("VM Dispatch Comparison");
    vj_benchmark_set_warmup(bench, 10);

#if defined(__GNUC__) || defined(__clang__)
    vj_benchmark_run(bench, "dispatch/computed_goto", iterations, bench_computed_goto, &ctx);
#else
    fprintf(stderr, "Note: computed goto unavailable on this compiler\n");
#endif
    vj_benchmark_run(bench, "dispatch/switch", iterations, bench_switch_dispatch, &ctx);

    VJBenchFormat fmt = VJ_BENCH_FORMAT_TEXT;
    if (strcmp(format, "json") == 0) {
        fmt = VJ_BENCH_FORMAT_JSON;
    }

    if (output_file) {
        vj_benchmark_save(bench, output_file, fmt);
        printf("Results saved to: %s\n", output_file);
    } else {
        vj_benchmark_report(bench, stdout, fmt);
    }

    vj_benchmark_destroy(bench);
    return 0;
}
