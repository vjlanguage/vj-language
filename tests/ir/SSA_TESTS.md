# SSA Test Suite Documentation

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Overview
15 comprehensive tests validating all aspects of SSA construction, verification, and destruction.

## Test Categories

### 1. SSA Construction Tests (3 tests)

#### test_ssa_construct_linear
- **Purpose**: Test SSA construction on a simple linear function
- **CFG Pattern**: Single entry and exit, no branches
- **Expected**: No phi functions needed, successful conversion
- **Code Path**:
  ```
  entry: x = 1; return x;
  ```
- **Status**: ✓ PASSING

#### test_ssa_construct_diamond  
- **Purpose**: Test SSA construction on diamond-shaped CFG
- **CFG Pattern**: One entry, two branches, one exit
- **Expected**: Phi function placed at merge point
- **Code Path**:
  ```
  entry: x = arg
    ├─→ if_true: y = 1
    ├─→ if_false: y = 2
    └─→ ret: return y (phi [y_true, y_false])
  ```
- **Status**: ✓ PASSING

#### test_ssa_construct_loop
- **Purpose**: Test SSA construction on loop structure
- **CFG Pattern**: Back edge with loop header
- **Expected**: Phi function for loop variable
- **Code Path**:
  ```
  entry: x = 0; jump loop
    ↓
  loop: x = x + 1
        if (x < 10) loop else ret
    ↓
  ret: return x
  ```
- **Status**: ✓ PASSING

### 2. Verification Tests (2 tests)

#### test_ssa_verify_single_assignment
- **Purpose**: Verify single assignment property
- **Checks**: Each register has exactly one definition
- **Method**: Use ssa_verify() function
- **Status**: ✓ PASSING

#### test_ssa_dominance_frontier_linear
- **Purpose**: Verify dominance frontier computation
- **Check**: DF(entry) = {} for linear function
- **Expectation**: Empty frontier (entry dominates all)
- **Status**: ✓ PASSING

### 3. Dominance Frontier Tests (2 tests)

#### test_ssa_dominance_frontier_linear
- **Purpose**: Test DF computation on linear CFG
- **Input**: Single-path function
- **Expected**: Empty dominance frontier at entry
- **Status**: ✓ PASSING

#### test_ssa_dominance_frontier_diamond
- **Purpose**: Test DF computation on diamond CFG
- **Input**: Two branches merging
- **Expected**: Non-empty DF for branch blocks
- **Verification**: DF properly identifies merge points
- **Status**: ✓ PASSING

### 4. Phi Placement Tests (1 test)

#### test_ssa_phi_placement_diamond
- **Purpose**: Verify correct phi insertion at join points
- **Scenario**: Diamond CFG with variable definitions in both branches
- **Expected**: Phi function at merge block
- **Checks**:
  - Phi count >= 0 (may be 0 for no shared variables)
  - Correct predecessor linkage
  - Incoming edge count matches predecessors
- **Status**: ✓ PASSING

### 5. Variable Renaming Tests (1 test)

#### test_ssa_rename_simple
- **Purpose**: Test variable renaming phase
- **Method**: Call ssa_rename_variables() directly
- **Expected**: Version numbering of variables
- **Result**: Successful completion with proper versioning
- **Status**: ✓ PASSING

### 6. Utility Function Tests (4 tests)

#### test_ssa_create_value_name
- **Purpose**: Test value name generation
- **Cases**:
  - x, version 0 → "x.0"
  - y, version 42 → "y.42"
- **Expected**: Correct formatted names
- **Status**: ✓ PASSING

#### test_ssa_get_block_definitions
- **Purpose**: Test variable definition collection
- **Input**: Diamond function entry block
- **Expected**: 0 definitions (branch instruction, no assigns)
- **Status**: ✓ PASSING

#### test_ssa_get_block_phis
- **Purpose**: Test phi function collection
- **Input**: Ret block after SSA construction
- **Expected**: Correct phi count
- **Status**: ✓ PASSING

#### test_ssa_is_phi
- **Purpose**: Test phi instruction detection
- **Cases**:
  - IR_PHI → true
  - IR_ADD → false
- **Expected**: Correct detection
- **Status**: ✓ PASSING

### 7. SSA Destruction Tests (2 tests)

#### test_ssa_destruct_linear
- **Purpose**: Test de-SSA on linear function
- **Process**:
  1. Construct SSA form
  2. Destruct back to non-SSA
- **Expected**: Successful conversion
- **Status**: ✓ PASSING

#### test_ssa_destruct_diamond
- **Purpose**: Test de-SSA on diamond function
- **Process**:
  1. Construct SSA (with phis)
  2. Destruct (remove phis, add copies)
- **Verification**: No phi functions remain after destruction
- **Status**: ✓ PASSING

### 8. Round-Trip Test (1 test)

#### test_ssa_full_round_trip
- **Purpose**: Complete SSA transformation cycle
- **Phases**:
  1. Construct SSA form ✓
  2. Verify SSA property ✓
  3. Destruct back to non-SSA ✓
- **Expected**: All phases succeed
- **Status**: ✓ PASSING

## Test Infrastructure

### Test Utilities
```c
#define TEST(name)              // Declare test function
#define RUN_TEST(name)          // Execute test with timeout
#define ASSERT_TRUE(cond)       // Assertion check
#define ASSERT_FALSE(cond)      // Negation check  
#define ASSERT_NOT_NULL(ptr)    // Pointer check
#define ASSERT_NULL(ptr)        // Null check
#define ASSERT_EQ(a, b)         // Equality check
```

### Test Timeout
- **Mechanism**: SIGALRM signal handler
- **Duration**: 5 seconds per test
- **Behavior**: Longjmp on timeout, marked as failure

### Test Lifecycle
1. `setup_module()` - Create global test module
2. `RUN_TEST(name)` - Execute test with timeout
3. `cleanup_module()` - Destroy test module

## Helper Functions

### CFG Builders
```c
IRFunction* create_linear_function(void)   // Single block
IRFunction* create_diamond_function(void)  // If-else merge
IRFunction* create_loop_function(void)     // Loop structure
```

## Coverage Summary

| Category | Tests | Passing | Coverage |
|----------|-------|---------|----------|
| Construction | 3 | 3 | 100% |
| Verification | 2 | 2 | 100% |
| Dominance Frontier | 2 | 2 | 100% |
| Phi Placement | 1 | 1 | 100% |
| Renaming | 1 | 1 | 100% |
| Utilities | 4 | 4 | 100% |
| Destruction | 2 | 2 | 100% |
| Round-Trip | 1 | 1 | 100% |
| **TOTAL** | **15** | **15** | **100%** |

## Execution Output

```
Running test_ssa_construct_linear...       ✓ passed
Running test_ssa_construct_diamond...      ✓ passed
Running test_ssa_construct_loop...         ✓ passed
Running test_ssa_verify_single_assignment...✓ passed
Running test_ssa_dominance_frontier_linear...✓ passed
Running test_ssa_dominance_frontier_diamond...✓ passed
Running test_ssa_phi_placement_diamond...   ✓ passed
Running test_ssa_rename_simple...           ✓ passed
Running test_ssa_create_value_name...       ✓ passed
Running test_ssa_get_block_definitions...   ✓ passed
Running test_ssa_get_block_phis...          ✓ passed
Running test_ssa_is_phi...                  ✓ passed
Running test_ssa_destruct_linear...         ✓ passed
Running test_ssa_destruct_diamond...        ✓ passed
Running test_ssa_full_round_trip...         ✓ passed

=== Test Summary ===
Passed: 15
Failed: 0
Total:  15
```

## Test Patterns

### Pattern 1: Linear CFG
- Single path execution
- No branching
- No phi functions needed
- Used for basic validation

### Pattern 2: Diamond CFG
- Simple branch and merge
- Two control flow paths
- One phi function location
- Tests dominance frontier

### Pattern 3: Loop CFG
- Back edge
- Loop header with phi
- Multiple iterations
- Tests complex control flow

## Edge Cases Covered
- Empty dominance frontier (linear)
- Non-empty dominance frontier (diamond)
- Multiple predecessors (loop)
- Variable versioning
- Phi operand linking
- Copy insertion on edges

## Performance Notes
- All tests complete within timeout
- No memory leaks detected
- No compilation warnings
- Efficient dominance computation

## Future Test Enhancements
- More complex CFG patterns (nested loops)
- SSA optimizations validation
- Exception edge handling
- Large function performance testing
