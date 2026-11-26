//! Static module imports are parsed as part of the complete source syntax tree.

use crate::diagnostics::ParseError;
use crate::module_graph::SourceParser;
use crate::syntax::{self, ImportDecl, Module};
use std::sync::Arc;

#[derive(Clone, Debug, Default)]
pub struct VjSourceParser;

impl SourceParser for VjSourceParser {
    fn parse_module(&self, source: Arc<str>) -> Result<Module, Vec<ParseError>> {
        syntax::parse_shared_module(source)
    }
}

impl VjSourceParser {
    pub fn parse(&self, source: &str) -> Result<Vec<ImportDecl>, Vec<ParseError>> {
        syntax::parse_module(source).map(|module| syntax::imports(&module))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::syntax::ImportBindingKind;

    #[test]
    fn parses_import_forms_as_module_items() {
        crate::isolate_test!(
            parses_import_forms_as_module_items,
            __isolated_body_parses_import_forms_as_module_items
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_import_forms_as_module_items() {
        let source = r#"
import json from "std.json";
import { Request, createApp as makeApp } from 'vj-express/app';
import * as fs from "std.fs";
func main() { let text = "import hidden from 'string'"; }
"#;
        let imports = VjSourceParser.parse(source).unwrap();
        assert_eq!(imports.len(), 3);
        assert_eq!(imports[0].specifier, "std.json");
        assert_eq!(imports[0].bindings[0].kind, ImportBindingKind::Default);
        assert_eq!(imports[1].specifier, "vj-express/app");
        assert_eq!(
            imports[1].bindings[0].kind,
            ImportBindingKind::Named("Request".to_owned())
        );
        assert_eq!(imports[1].bindings[1].local_name, "makeApp");
        assert_eq!(imports[2].bindings[0].kind, ImportBindingKind::Namespace);
    }

    #[test]
    fn ignores_dynamic_import_calls_and_import_text_in_literals() {
        crate::isolate_test!(
            ignores_dynamic_import_calls_and_import_text_in_literals,
            __isolated_body_ignores_dynamic_import_calls_and_import_text_in_literals
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_ignores_dynamic_import_calls_and_import_text_in_literals() {
        let source = "import(\"dynamic\"); let text = `import fake from \"literal\"`; import real from \"./real\";";
        let imports = VjSourceParser.parse(source).unwrap();
        assert_eq!(
            imports
                .iter()
                .map(|item| item.specifier.as_str())
                .collect::<Vec<_>>(),
            ["./real"]
        );
    }

    #[test]
    fn malformed_static_import_is_a_syntax_error() {
        crate::isolate_test!(
            malformed_static_import_is_a_syntax_error,
            __isolated_body_malformed_static_import_is_a_syntax_error
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_malformed_static_import_is_a_syntax_error() {
        let errors = VjSourceParser
            .parse("import { Missing as } from \"module\";")
            .unwrap_err();
        assert!(errors[0].byte_offset.is_some());
    }

    #[test]
    fn standard_library_intrinsics_are_registered_by_the_host() {
        crate::isolate_test!(
            standard_library_intrinsics_are_registered_by_the_host,
            __isolated_body_standard_library_intrinsics_are_registered_by_the_host
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_standard_library_intrinsics_are_registered_by_the_host() {
        use crate::syntax::ImportBindingKind;
        use std::collections::{BTreeMap, BTreeSet};
        use std::path::{Path, PathBuf};

        fn visit(directory: &Path, files: &mut Vec<PathBuf>) {
            for entry in std::fs::read_dir(directory).unwrap() {
                let path = entry.unwrap().path();
                if path.is_dir() {
                    visit(&path, files);
                } else if path.extension().is_some_and(|extension| extension == "vj") {
                    files.push(path);
                }
            }
        }

        let mut host_functions = BTreeMap::new();
        for module in crate::host::modules() {
            let functions = module
                .functions
                .into_iter()
                .map(|function| function.name)
                .collect::<BTreeSet<_>>();
            assert!(
                host_functions
                    .insert(module.key.name.clone(), functions)
                    .is_none(),
                "duplicate Rust host module registration: {}",
                module.key.name
            );
        }

        let stdlib_root = Path::new(env!("CARGO_MANIFEST_DIR")).join("stdlib/std");
        let mut files = Vec::new();
        visit(&stdlib_root, &mut files);
        files.sort();

        let mut imported_functions = BTreeMap::<String, BTreeSet<String>>::new();
        for path in files {
            let source = std::fs::read_to_string(&path).unwrap();
            let imports = VjSourceParser
                .parse(&source)
                .unwrap_or_else(|errors| panic!("{}: {errors:?}", path.display()));
            for import in imports {
                if !import.specifier.starts_with("intrinsic.") {
                    continue;
                }
                let functions = imported_functions
                    .entry(import.specifier.clone())
                    .or_default();
                for binding in import.bindings {
                    let ImportBindingKind::Named(name) = binding.kind else {
                        panic!(
                            "{} imports a non-named intrinsic binding from {}",
                            path.display(),
                            import.specifier
                        );
                    };
                    functions.insert(name);
                }
            }
        }

        for (module_name, imported) in &imported_functions {
            let registered = host_functions.get(module_name).unwrap_or_else(|| {
                panic!("standard library imports unregistered host module {module_name}")
            });
            for function in imported.difference(registered) {
                panic!(
                    "standard library imports unregistered host function {module_name}.{function}"
                );
            }
        }
        assert_eq!(imported_functions.len(), 18);
        assert_eq!(
            imported_functions
                .values()
                .map(BTreeSet::len)
                .sum::<usize>(),
            103
        );
    }

    #[test]
    fn parses_every_selected_non_test_source_file() {
        crate::isolate_test!(
            parses_every_selected_non_test_source_file,
            __isolated_body_parses_every_selected_non_test_source_file
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_every_selected_non_test_source_file() {
        fn visit(directory: &std::path::Path, files: &mut Vec<std::path::PathBuf>) {
            for entry in std::fs::read_dir(directory).unwrap() {
                let path = entry.unwrap().path();
                if path.is_dir() {
                    if !matches!(
                        path.file_name().and_then(|name| name.to_str()),
                        Some("tests" | "node_modules" | ".vjbuild" | "runtime" | "dist" | "data")
                    ) {
                        visit(&path, files);
                    }
                } else if path.extension().is_some_and(|extension| extension == "vj") {
                    files.push(path);
                }
            }
        }
        let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
            .parent()
            .unwrap();
        let mut files = Vec::new();
        for directory in [
            root.join("vjblog"),
            root.join("stdlib/express"),
            root.join("stdlib/std"),
        ] {
            if directory.is_dir() {
                visit(&directory, &mut files);
            }
        }
        files.sort();
        assert_eq!(
            files.len(),
            98,
            "update the corpus inventory and record any scope change"
        );
        for path in files {
            let source = std::fs::read_to_string(&path).unwrap();
            let module = syntax::parse_module(&source)
                .unwrap_or_else(|errors| panic!("{}: {errors:?}", path.display()));
            for item in &module.items {
                let syntax::ItemKind::Function(function) = &item.kind else {
                    continue;
                };
                for parameter in &function.parameters {
                    assert!(
                        parameter.ty.is_some(),
                        "named function parameter in {} lacks a type at byte {}",
                        path.display(),
                        parameter.name.span.start
                    );
                }
            }
        }
    }
}
