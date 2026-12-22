fn main() {
    let version_file = "../../VERSION";
    println!("cargo:rerun-if-changed={version_file}");
    let version = std::fs::read_to_string(version_file).expect("read VJ release version");
    println!("cargo:rustc-env=VJ_RELEASE_VERSION={}", version.trim());
    println!(
        "cargo:rustc-env=VJ_RUST_TARGET={}",
        std::env::var("TARGET").expect("Cargo target")
    );

    println!("cargo:rerun-if-env-changed=VJ_RUST_DISTRIBUTION");
    if std::env::var_os("VJ_RUST_DISTRIBUTION").is_some() {
        println!("cargo:rustc-env=VJ_RUST_DISTRIBUTION=1");
    }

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
