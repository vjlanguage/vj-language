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
    fn registered_host_modules_accept_their_vj_imports() {
        crate::isolate_test!(
            registered_host_modules_accept_their_vj_imports,
            __isolated_body_registered_host_modules_accept_their_vj_imports
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_registered_host_modules_accept_their_vj_imports() {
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

        let stdlib_root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../vj/rust/std");
        let mut files = Vec::new();
        visit(&stdlib_root, &mut files);
        files.sort();

        let mut imported_functions = BTreeMap::<String, BTreeSet<String>>::new();
        for path in files {
            let source = std::fs::read_to_string(&path).unwrap();
            let mut declaration = String::new();
            let mut imports = Vec::new();
            for line in source.lines() {
                let line = line.trim();
                if declaration.is_empty() {
                    if !line.starts_with("import ") {
                        continue;
                    }
                } else {
                    declaration.push('\n');
                }
                declaration.push_str(line);
                let complete = line.rsplit_once("from").is_some_and(|(_, target)| {
                    let target = target.trim().trim_end_matches(';').trim();
                    (target.starts_with('\'') && target.ends_with('\''))
                        || (target.starts_with('"') && target.ends_with('"'))
                });
                if complete {
                    imports.extend(
                        VjSourceParser
                            .parse(&declaration)
                            .unwrap_or_else(|errors| panic!("{}: {errors:?}", path.display())),
                    );
                    declaration.clear();
                }
            }
            assert!(declaration.is_empty(), "{}: incomplete import", path.display());
            for import in imports {
                if !import.specifier.starts_with("intrinsic.") {
                    continue;
                }
                let Some(registered) = host_functions.get(&import.specifier) else {
                    continue;
                };
                let names = import
                    .bindings
                    .iter()
                    .map(|binding| {
                        let ImportBindingKind::Named(name) = &binding.kind else {
                            panic!(
                                "{} imports a non-named intrinsic binding from {}",
                                path.display(),
                                import.specifier
                            );
                        };
                        name
                    })
                    .cloned()
                    .collect::<Vec<_>>();
                if names.iter().any(|name| !registered.contains(name)) {
                    continue;
                }
                imported_functions
                    .entry(import.specifier.clone())
                    .or_default()
                    .extend(names);
            }
        }

        assert!(!imported_functions.is_empty());
    }

    #[test]
    fn parses_a_vj_source_file_with_typed_parameters() {
        crate::isolate_test!(
            parses_a_vj_source_file_with_typed_parameters,
            __isolated_body_parses_a_vj_source_file_with_typed_parameters
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_a_vj_source_file_with_typed_parameters() {
        let path = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
            .parent()
            .unwrap()
            .parent()
            .unwrap()
            .join("tests/generics/testGenericFunctions.vj");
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
