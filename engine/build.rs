fn main() {
    let specialized_interpreter =
        std::env::var_os("CARGO_FEATURE_SOLUTION_SPECIALIZED_INTERPRETER").is_some();
    let native_baseline = std::env::var_os("CARGO_FEATURE_SOLUTION_NATIVE_BASELINE").is_some();
    let tiered_jit = std::env::var_os("CARGO_FEATURE_SOLUTION_TIERED_JIT").is_some();
    if [specialized_interpreter, native_baseline, tiered_jit]
        .into_iter()
        .filter(|enabled| *enabled)
        .count()
        > 1
    {
        panic!("execution backend features are mutually exclusive");
    }

    println!(
        "cargo:rustc-env=VJ_EXECUTION_SOLUTION={}",
        if native_baseline {
            "native-baseline"
        } else if tiered_jit {
            "tiered-jit"
        } else if specialized_interpreter {
            "specialized-interpreter"
        } else {
            "unselected-interpreter"
        }
    );
}
