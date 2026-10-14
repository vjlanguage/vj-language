/**
 * @file bench_comparison.cpp
 * @brief Cross-Language Benchmark Comparison
 * 
 * Provides standardized benchmarks that can be compared
 * with implementations in other languages:
 * - Python
 * - JavaScript/Node.js
 * - Lua
 * - Ruby
 * - Go (compiled)
 * - Rust (compiled)
 */

extern "C" {
#include "vj/benchmark.hpp"
}


#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>

// ============================================================================
// Standard Benchmark Suite
// ============================================================================

/**
 * These benchmarks are designed to be easily portable to other languages.
 * Each benchmark has a reference implementation in multiple languages
 * stored in benchmarks/comparison/
 */

// ----------------------------------------------------------------------------
// 1. Fibonacci (Recursive) - Tests function call overhead
// ----------------------------------------------------------------------------

static int fib_recursive(int n) {
    if (n <= 1) return n;
    return fib_recursive(n - 1) + fib_recursive(n - 2);
}

static void bench_fib_recursive(void* ud) {
    (void)ud;
    volatile int result = fib_recursive(25);
    (void)result;
}

// ----------------------------------------------------------------------------
// 2. Fibonacci (Iterative) - Tests loop performance
// ----------------------------------------------------------------------------

static long fib_iterative(int n) {
    if (n <= 1) return n;
    long a = 0, b = 1;
    for (int i = 2; i <= n; i++) {
        long temp = a + b;
        a = b;
        b = temp;
    }
    return b;
}

static void bench_fib_iterative(void* ud) {
    (void)ud;
    volatile long result = fib_iterative(40);
    (void)result;
}

// ----------------------------------------------------------------------------
// 3. Prime Sieve - Tests array/memory access
// ----------------------------------------------------------------------------

static int count_primes(int limit) {
    if (limit < 2) return 0;
    
    char* sieve = static_cast<char*>(calloc(limit + 1, 1));
    if (!sieve) return 0;
    
    int count = 0;
    for (int i = 2; i <= limit; i++) {
        if (!sieve[i]) {
            count++;
            for (int j = i * 2; j <= limit; j += i) {
                sieve[j] = 1;
            }
        }
    }
    
    free(sieve);
    return count;
}

static void bench_prime_sieve(void* ud) {
    (void)ud;
    volatile int result = count_primes(100000);
    (void)result;
}

// ----------------------------------------------------------------------------
// 4. N-Body Simulation - Tests floating-point math
// ----------------------------------------------------------------------------

typedef struct {
    double x, y, z;
    double vx, vy, vz;
    double mass;
} Body;

#define PI 3.141592653589793
#define SOLAR_MASS (4 * PI * PI)
#define DAYS_PER_YEAR 365.24

static Body bodies[5];

static void init_bodies(void) {
    // Sun
    bodies[0] = (Body){0, 0, 0, 0, 0, 0, SOLAR_MASS};
    
    // Jupiter
    bodies[1] = (Body){
        4.84143144246472090e+00,
        -1.16032004402742839e+00,
        -1.03622044471123109e-01,
        1.66007664274403694e-03 * DAYS_PER_YEAR,
        7.69901118419740425e-03 * DAYS_PER_YEAR,
        -6.90460016972063023e-05 * DAYS_PER_YEAR,
        9.54791938424326609e-04 * SOLAR_MASS
    };
    
    // Saturn
    bodies[2] = (Body){
        8.34336671824457987e+00,
        4.12479856412430479e+00,
        -4.03523417114321381e-01,
        -2.76742510726862411e-03 * DAYS_PER_YEAR,
        4.99852801234917238e-03 * DAYS_PER_YEAR,
        2.30417297573763929e-05 * DAYS_PER_YEAR,
        2.85885980666130812e-04 * SOLAR_MASS
    };
    
    // Uranus
    bodies[3] = (Body){
        1.28943695621391310e+01,
        -1.51111514016986312e+01,
        -2.23307578892655734e-01,
        2.96460137564761618e-03 * DAYS_PER_YEAR,
        2.37847173959480950e-03 * DAYS_PER_YEAR,
        -2.96589568540237556e-05 * DAYS_PER_YEAR,
        4.36624404335156298e-05 * SOLAR_MASS
    };
    
    // Neptune
    bodies[4] = (Body){
        1.53796971148509165e+01,
        -2.59193146099879641e+01,
        1.79258772950371181e-01,
        2.68067772490389322e-03 * DAYS_PER_YEAR,
        1.62824170038242295e-03 * DAYS_PER_YEAR,
        -9.51592254519715870e-05 * DAYS_PER_YEAR,
        5.15138902046611451e-05 * SOLAR_MASS
    };
}

static void advance_bodies(double dt) {
    for (int i = 0; i < 5; i++) {
        for (int j = i + 1; j < 5; j++) {
            double dx = bodies[i].x - bodies[j].x;
            double dy = bodies[i].y - bodies[j].y;
            double dz = bodies[i].z - bodies[j].z;
            
            double dist_sq = dx*dx + dy*dy + dz*dz;
            double dist = sqrt(dist_sq);
            double mag = dt / (dist_sq * dist);
            
            bodies[i].vx -= dx * bodies[j].mass * mag;
            bodies[i].vy -= dy * bodies[j].mass * mag;
            bodies[i].vz -= dz * bodies[j].mass * mag;
            
            bodies[j].vx += dx * bodies[i].mass * mag;
            bodies[j].vy += dy * bodies[i].mass * mag;
            bodies[j].vz += dz * bodies[i].mass * mag;
        }
    }
    
    for (int i = 0; i < 5; i++) {
        bodies[i].x += dt * bodies[i].vx;
        bodies[i].y += dt * bodies[i].vy;
        bodies[i].z += dt * bodies[i].vz;
    }
}

static void bench_nbody(void* ud) {
    (void)ud;
    init_bodies();
    for (int i = 0; i < 1000; i++) {
        advance_bodies(0.01);
    }
}

// ----------------------------------------------------------------------------
// 5. Binary Trees - Tests GC/allocation pressure
// ----------------------------------------------------------------------------

typedef struct TreeNode {
    struct TreeNode* left;
    struct TreeNode* right;
} TreeNode;

static TreeNode* make_tree(int depth) {
    TreeNode* node = static_cast<TreeNode*>(malloc(sizeof(TreeNode)));
    if (depth > 0) {
        node->left = make_tree(depth - 1);
        node->right = make_tree(depth - 1);
    } else {
        node->left = nullptr;
        node->right = nullptr;
    }
    return node;
}

static int check_tree(TreeNode* node) {
    if (!node->left) return 1;
    return 1 + check_tree(node->left) + check_tree(node->right);
}

static void free_tree(TreeNode* node) {
    if (node->left) free_tree(node->left);
    if (node->right) free_tree(node->right);
    free(node);
}

static void bench_binary_trees(void* ud) {
    (void)ud;
    TreeNode* tree = make_tree(15);
    volatile int result = check_tree(tree);
    (void)result;
    free_tree(tree);
}

// ----------------------------------------------------------------------------
// 6. String Concatenation - Tests string handling
// ----------------------------------------------------------------------------

static void bench_string_concat(void* ud) {
    (void)ud;
    char buffer[10001];
    buffer[0] = '\0';
    
    for (int i = 0; i < 1000; i++) {
        strcat(buffer, "hello");
    }
    
    volatile size_t len = strlen(buffer);
    (void)len;
}

// ----------------------------------------------------------------------------
// 7. Hash Table Operations - Tests hash table performance
// ----------------------------------------------------------------------------

#define HASH_SIZE 10007

typedef struct HashEntry {
    char* key;
    int value;
    struct HashEntry* next;
} HashEntry;

static unsigned int hash_string(const char* str) {
    unsigned int hash = 5381;
    int c;
    while ((c = *str++)) {
        hash = ((hash << 5) + hash) + c;
    }
    return hash % HASH_SIZE;
}

static void bench_hash_table(void* ud) {
    (void)ud;
    HashEntry* table[HASH_SIZE] = {};
    
    // Insert
    for (int i = 0; i < 10000; i++) {
        char key[32];
        snprintf(key, sizeof(key), "key_%d", i);
        
        unsigned int h = hash_string(key);
        HashEntry* entry = static_cast<HashEntry*>(malloc(sizeof(HashEntry)));
        entry->key = strdup(key);
        entry->value = i;
        entry->next = table[h];
        table[h] = entry;
    }
    
    // Lookup
    volatile int sum = 0;
    for (int i = 0; i < 10000; i++) {
        char key[32];
        snprintf(key, sizeof(key), "key_%d", i);
        
        unsigned int h = hash_string(key);
        for (HashEntry* e = table[h]; e; e = e->next) {
            if (strcmp(e->key, key) == 0) {
                sum += e->value;
                break;
            }
        }
    }
    (void)sum;
    
    // Cleanup
    for (int i = 0; i < HASH_SIZE; i++) {
        HashEntry* e = table[i];
        while (e) {
            HashEntry* next = e->next;
            free(e->key);
            free(e);
            e = next;
        }
    }
}

// ----------------------------------------------------------------------------
// 8. Matrix Multiplication - Tests numerical computing
// ----------------------------------------------------------------------------

#define MATRIX_SIZE 100

static void matrix_multiply(double* a, double* b, double* c, int n) {
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            double sum = 0;
            for (int k = 0; k < n; k++) {
                sum += a[i * n + k] * b[k * n + j];
            }
            c[i * n + j] = sum;
        }
    }
}

static void bench_matrix_mult(void* ud) {
    (void)ud;
    double* a = static_cast<double*>(malloc(MATRIX_SIZE * MATRIX_SIZE * sizeof(double)));
    double* b = static_cast<double*>(malloc(MATRIX_SIZE * MATRIX_SIZE * sizeof(double)));
    double* c = static_cast<double*>(malloc(MATRIX_SIZE * MATRIX_SIZE * sizeof(double)));
    
    // Initialize
    for (int i = 0; i < MATRIX_SIZE * MATRIX_SIZE; i++) {
        a[i] = (double)(i % 100) / 100.0;
        b[i] = (double)((i + 50) % 100) / 100.0;
    }
    
    matrix_multiply(a, b, c, MATRIX_SIZE);
    
    volatile double sum = 0;
    for (int i = 0; i < MATRIX_SIZE * MATRIX_SIZE; i++) {
        sum += c[i];
    }
    (void)sum;
    
    free(a);
    free(b);
    free(c);
}

// ----------------------------------------------------------------------------
// 9. Quicksort - Tests recursive algorithms
// ----------------------------------------------------------------------------

static void swap(int* a, int* b) {
    int t = *a;
    *a = *b;
    *b = t;
}

static int partition(int* arr, int low, int high) {
    int pivot = arr[high];
    int i = low - 1;
    
    for (int j = low; j < high; j++) {
        if (arr[j] < pivot) {
            i++;
            swap(&arr[i], &arr[j]);
        }
    }
    swap(&arr[i + 1], &arr[high]);
    return i + 1;
}

static void quicksort(int* arr, int low, int high) {
    if (low < high) {
        int pi = partition(arr, low, high);
        quicksort(arr, low, pi - 1);
        quicksort(arr, pi + 1, high);
    }
}

static void bench_quicksort(void* ud) {
    (void)ud;
    int n = 10000;
    int* arr = static_cast<int*>(malloc(n * sizeof(int)));
    
    // Initialize with pseudo-random values
    for (int i = 0; i < n; i++) {
        arr[i] = (i * 1103515245 + 12345) % n;
    }
    
    quicksort(arr, 0, n - 1);
    
    volatile int first = arr[0];
    volatile int last = arr[n - 1];
    (void)first;
    (void)last;
    
    free(arr);
}

// ----------------------------------------------------------------------------
// 10. JSON-like Parsing - Tests string processing
// ----------------------------------------------------------------------------

static int count_json_tokens(const char* json) {
    int count = 0;
    int in_string = 0;
    
    for (const char* p = json; *p; p++) {
        if (*p == '"' && (p == json || *(p-1) != '\\')) {
            in_string = !in_string;
            count++;
        } else if (!in_string) {
            if (*p == '{' || *p == '}' || *p == '[' || *p == ']' ||
                *p == ':' || *p == ',') {
                count++;
            }
        }
    }
    return count;
}

static void bench_json_parse(void* ud) {
    (void)ud;
    const char* json = 
        "{\"name\":\"John\",\"age\":30,\"cars\":[\"Ford\",\"BMW\",\"Fiat\"],"
        "\"address\":{\"street\":\"Main St\",\"city\":\"NYC\"},"
        "\"active\":true,\"balance\":1234.56}";
    
    volatile int total = 0;
    for (int i = 0; i < 10000; i++) {
        total += count_json_tokens(json);
    }
    (void)total;
}

// ============================================================================
// Comparison Data
// ============================================================================

typedef struct {
    const char* name;
    const char* description;
    double vj_ns;           // VJ result (filled in by runner)
    double python_ns;       // Reference (from external runs)
    double nodejs_ns;
    double lua_ns;
    double ruby_ns;
    double go_ns;
    double rust_ns;
    double c_ns;            // C reference (this file)
} ComparisonResult;

static ComparisonResult comparison_results[] = {
    {"fib_recursive_25", "Recursive Fibonacci(25)", 0, 0, 0, 0, 0, 0, 0, 0},
    {"fib_iterative_40", "Iterative Fibonacci(40)", 0, 0, 0, 0, 0, 0, 0, 0},
    {"prime_sieve_100k", "Prime Sieve to 100,000", 0, 0, 0, 0, 0, 0, 0, 0},
    {"nbody_1k", "N-Body 1000 steps", 0, 0, 0, 0, 0, 0, 0, 0},
    {"binary_trees_15", "Binary Trees depth 15", 0, 0, 0, 0, 0, 0, 0, 0},
    {"string_concat_1k", "String concat 1000x", 0, 0, 0, 0, 0, 0, 0, 0},
    {"hash_table_10k", "Hash table 10k ops", 0, 0, 0, 0, 0, 0, 0, 0},
    {"matrix_mult_100", "Matrix 100x100 mult", 0, 0, 0, 0, 0, 0, 0, 0},
    {"quicksort_10k", "Quicksort 10k elements", 0, 0, 0, 0, 0, 0, 0, 0},
    {"json_parse_10k", "JSON-like parse 10k", 0, 0, 0, 0, 0, 0, 0, 0},
    {nullptr, nullptr, 0, 0, 0, 0, 0, 0, 0, 0}
};

// ============================================================================
// Runner
// ============================================================================

typedef struct {
    const char* name;
    VJBenchFunc func;
    size_t iterations;
} BenchDef;

static const BenchDef BENCHMARKS[] = {
    {"comparison/fib_recursive_25", bench_fib_recursive, 100},
    {"comparison/fib_iterative_40", bench_fib_iterative, 10000},
    {"comparison/prime_sieve_100k", bench_prime_sieve, 100},
    {"comparison/nbody_1k", bench_nbody, 100},
    {"comparison/binary_trees_15", bench_binary_trees, 10},
    {"comparison/string_concat_1k", bench_string_concat, 1000},
    {"comparison/hash_table_10k", bench_hash_table, 100},
    {"comparison/matrix_mult_100", bench_matrix_mult, 100},
    {"comparison/quicksort_10k", bench_quicksort, 100},
    {"comparison/json_parse_10k", bench_json_parse, 100},
    {nullptr, nullptr, 0}
};

int bench_run_comparison(VJBenchmark* bench) {
    printf("Running Cross-Language Comparison Benchmarks (C reference)\n");
    printf("============================================================\n\n");
    
    for (const BenchDef* def = BENCHMARKS; def->name != nullptr; def++) {
        vj_benchmark_run(bench, def->name, def->iterations, nullptr, def->func);
    }
    
    return 0;
}

void bench_export_comparison_report(const char* path) {
    FILE* f = fopen(path, "w");
    if (!f) return;
    
    fprintf(f, "# VJ Language Benchmark Comparison\n\n");
    fprintf(f, "Comparison with other programming languages.\n\n");
    
    fprintf(f, "| Benchmark | Description | VJ | Python | Node.js | Lua | Go | Rust | C |\n");
    fprintf(f, "|-----------|-------------|----:|-------:|--------:|----:|---:|-----:|--:|\n");
    
    for (ComparisonResult* r = comparison_results; r->name; r++) {
        fprintf(f, "| %s | %s | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f |\n",
                r->name, r->description,
                r->vj_ns / 1e6,  // Convert to ms
                r->python_ns / 1e6,
                r->nodejs_ns / 1e6,
                r->lua_ns / 1e6,
                r->go_ns / 1e6,
                r->rust_ns / 1e6,
                r->c_ns / 1e6);
    }
    
    fprintf(f, "\n*Times in milliseconds. Lower is better.*\n");
    
    fclose(f);
}

// ============================================================================
// Main
// ============================================================================

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;
    
    VJBenchmark* bench = vj_benchmark_create("Cross-Language Comparison");
    if (!bench) {
        fprintf(stderr, "Failed to create benchmark suite\n");
        return 1;
    }
    
    vj_benchmark_set_warmup(bench, 5);
    
    bench_run_comparison(bench);
    
    vj_benchmark_report(bench, stdout, VJ_BENCH_FORMAT_TEXT);
    vj_benchmark_export(bench, "benchmarks/results/comparison.json", VJ_BENCH_FORMAT_JSON);
    
    bench_export_comparison_report("benchmarks/results/comparison.md");
    
    vj_benchmark_destroy(bench);
    
    return 0;
}
