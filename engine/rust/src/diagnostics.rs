//! Source diagnostics shared by lexical, syntax, and module-loading phases.

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct ParseError {
    pub byte_offset: Option<usize>,
    pub message: String,
}
