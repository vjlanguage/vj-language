//! Shared source tokenization for the replacement frontend.
//!
//! Tokens borrow their spelling through byte spans into the compilation
//! session's immutable source buffer. This lexer currently covers the syntax
//! needed by the selected application corpus; it is not yet the complete VJ
//! language lexer.

use crate::diagnostics::ParseError;

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) enum NumberKind {
    Integer,
    Float,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) enum TokenKind {
    Identifier,
    Number(NumberKind),
    StringLiteral,
    TemplateLiteral,
    Punctuation(char),
    Operator,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) struct Token {
    pub(crate) kind: TokenKind,
    pub(crate) start: usize,
    pub(crate) end: usize,
    pub(crate) newline_before: bool,
}

impl Token {
    pub(crate) fn text<'source>(&self, source: &'source str) -> &'source str {
        &source[self.start..self.end]
    }
}

pub(crate) fn tokenize(source: &str) -> Result<Vec<Token>, ParseError> {
    let bytes = source.as_bytes();
    let mut index = 0;
    let mut newline_before = false;
    let mut tokens = Vec::new();

    while index < bytes.len() {
        let byte = bytes[index];
        if byte.is_ascii_whitespace() {
            newline_before |= byte == b'\n' || byte == b'\r';
            index += 1;
            continue;
        }
        if bytes[index..].starts_with(b"//") {
            while index < bytes.len() && bytes[index] != b'\n' {
                index += 1;
            }
            newline_before = true;
            continue;
        }
        if bytes[index..].starts_with(b"/*") {
            let start = index;
            index = skip_block_comment(source, index)?;
            newline_before |= source[start..index]
                .bytes()
                .any(|value| value == b'\n' || value == b'\r');
            continue;
        }

        let start = index;
        let kind = if byte == b'"' || byte == b'\'' {
            index = skip_quoted_string(source, index)?;
            TokenKind::StringLiteral
        } else if byte == b'`' {
            index = skip_template(source, index)?;
            TokenKind::TemplateLiteral
        } else if byte.is_ascii_digit() {
            let (end, number_kind) = scan_number(source, index)?;
            index = end;
            TokenKind::Number(number_kind)
        } else {
            let character = source[index..].chars().next().unwrap();
            if is_identifier_start(character) {
                index += character.len_utf8();
                while index < bytes.len() {
                    let next = source[index..].chars().next().unwrap();
                    if !is_identifier_continue(next) {
                        break;
                    }
                    index += next.len_utf8();
                }
                TokenKind::Identifier
            } else if let Some(operator) = matching_operator(&source[index..]) {
                index += operator.len();
                TokenKind::Operator
            } else if "()[]{};,.:?@".contains(character) {
                index += character.len_utf8();
                TokenKind::Punctuation(character)
            } else if "+-*/%=!&|^~<>".contains(character) {
                index += character.len_utf8();
                TokenKind::Operator
            } else {
                return Err(ParseError {
                    byte_offset: Some(index),
                    message: format!("unsupported source character U+{:04X}", character as u32),
                });
            }
        };

        tokens.push(Token {
            kind,
            start,
            end: index,
            newline_before,
        });
        newline_before = false;
    }
    Ok(tokens)
}

fn matching_operator(source: &str) -> Option<&'static str> {
    const OPERATORS: &[&str] = &[
        "<<=", ">>=", "===", "!==", "??=", "**=", "&&=", "||=", "...", "..=", "->", "=>", "::",
        "?.", "??", "?:", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "++", "--", "==", "!=",
        "<=", ">=", "<<", ">>", "**", "&&", "||", "..",
    ];
    OPERATORS
        .iter()
        .copied()
        .find(|operator| source.starts_with(operator))
}

fn scan_number(source: &str, start: usize) -> Result<(usize, NumberKind), ParseError> {
    let bytes = source.as_bytes();
    let mut index = start;
    if bytes[index] == b'0' && index + 1 < bytes.len() {
        let radix = match bytes[index + 1] {
            b'x' | b'X' => Some(16),
            b'b' | b'B' => Some(2),
            b'o' | b'O' => Some(8),
            _ => None,
        };
        if let Some(radix) = radix {
            index += 2;
            let digits_start = index;
            index = scan_digit_sequence(bytes, index, radix);
            if index == digits_start || bytes[index - 1] == b'_' {
                return Err(number_error(start, "base-prefixed integer requires digits"));
            }
            if bytes
                .get(index)
                .is_some_and(|byte| *byte == b'_' || byte.is_ascii_alphanumeric())
            {
                return Err(number_error(
                    start,
                    "invalid digit in base-prefixed integer",
                ));
            }
            return Ok((index, NumberKind::Integer));
        }
    }

    index = scan_digit_sequence(bytes, index, 10);
    let mut kind = NumberKind::Integer;
    if bytes.get(index) == Some(&b'.') && bytes.get(index + 1).is_some_and(u8::is_ascii_digit) {
        index += 1;
        index = scan_digit_sequence(bytes, index, 10);
        kind = NumberKind::Float;
    }
    if matches!(bytes.get(index), Some(b'e' | b'E')) {
        kind = NumberKind::Float;
        index += 1;
        if matches!(bytes.get(index), Some(b'+' | b'-')) {
            index += 1;
        }
        let exponent_start = index;
        index = scan_digit_sequence(bytes, index, 10);
        if index == exponent_start || bytes[index - 1] == b'_' {
            return Err(number_error(
                start,
                "floating-point exponent requires digits",
            ));
        }
    }
    if bytes.get(index) == Some(&b'_') {
        return Err(number_error(
            start,
            "numeric separators must appear between digits",
        ));
    }
    if bytes
        .get(index)
        .is_some_and(|byte| byte.is_ascii_alphabetic())
    {
        return Err(number_error(start, "numeric suffixes are not supported"));
    }
    Ok((index, kind))
}

fn scan_digit_sequence(bytes: &[u8], mut index: usize, radix: u32) -> usize {
    let start = index;
    let mut previous_was_digit = false;
    while let Some(&byte) = bytes.get(index) {
        if digit_value(byte).is_some_and(|digit| digit < radix) {
            previous_was_digit = true;
            index += 1;
        } else if byte == b'_'
            && previous_was_digit
            && bytes
                .get(index + 1)
                .and_then(|next| digit_value(*next))
                .is_some_and(|digit| digit < radix)
        {
            previous_was_digit = false;
            index += 1;
        } else {
            break;
        }
    }
    if index == start { start } else { index }
}

fn digit_value(byte: u8) -> Option<u32> {
    match byte {
        b'0'..=b'9' => Some(u32::from(byte - b'0')),
        b'a'..=b'f' => Some(u32::from(byte - b'a' + 10)),
        b'A'..=b'F' => Some(u32::from(byte - b'A' + 10)),
        _ => None,
    }
}

fn number_error(start: usize, message: &str) -> ParseError {
    ParseError {
        byte_offset: Some(start),
        message: message.to_owned(),
    }
}

fn skip_quoted_string(source: &str, start: usize) -> Result<usize, ParseError> {
    let bytes = source.as_bytes();
    let quote = bytes[start];
    let mut index = start + 1;
    while index < bytes.len() {
        match bytes[index] {
            current if current == quote => return Ok(index + 1),
            b'\n' | b'\r' => {
                return Err(ParseError {
                    byte_offset: Some(index),
                    message: "newline in quoted string".to_owned(),
                });
            }
            b'\\' => {
                if index + 1 >= bytes.len() {
                    break;
                }
                let next = source[index + 1..].chars().next().unwrap();
                index += 1 + next.len_utf8();
            }
            _ => index += source[index..].chars().next().unwrap().len_utf8(),
        }
    }
    Err(ParseError {
        byte_offset: Some(start),
        message: "unterminated quoted string".to_owned(),
    })
}

fn skip_block_comment(source: &str, start: usize) -> Result<usize, ParseError> {
    let bytes = source.as_bytes();
    let mut index = start + 2;
    let mut depth = 1_u32;
    while index + 1 < bytes.len() {
        if bytes[index..].starts_with(b"/*") {
            depth += 1;
            index += 2;
        } else if bytes[index..].starts_with(b"*/") {
            depth -= 1;
            index += 2;
            if depth == 0 {
                return Ok(index);
            }
        } else {
            index += 1;
        }
    }
    Err(ParseError {
        byte_offset: Some(start),
        message: "unterminated block comment".to_owned(),
    })
}

fn skip_template(source: &str, start: usize) -> Result<usize, ParseError> {
    let bytes = source.as_bytes();
    let mut index = start + 1;
    while index < bytes.len() {
        match bytes[index] {
            b'\\' => index = (index + 2).min(bytes.len()),
            b'`' => return Ok(index + 1),
            b'$' if bytes.get(index + 1) == Some(&b'{') => {
                index = skip_template_expression(source, index + 2, start)?;
            }
            _ => index += 1,
        }
    }
    Err(ParseError {
        byte_offset: Some(start),
        message: "unterminated template literal".to_owned(),
    })
}

fn skip_template_expression(
    source: &str,
    mut index: usize,
    template_start: usize,
) -> Result<usize, ParseError> {
    let bytes = source.as_bytes();
    let mut brace_depth = 1_u32;
    while index < bytes.len() {
        if bytes[index..].starts_with(b"//") {
            while index < bytes.len() && bytes[index] != b'\n' {
                index += 1;
            }
            continue;
        }
        if bytes[index..].starts_with(b"/*") {
            index = skip_block_comment(source, index)?;
            continue;
        }
        match bytes[index] {
            b'\'' | b'"' => index = skip_quoted_string(source, index)?,
            b'`' => index = skip_template(source, index)?,
            b'{' => {
                brace_depth += 1;
                index += 1;
            }
            b'}' => {
                brace_depth -= 1;
                index += 1;
                if brace_depth == 0 {
                    return Ok(index);
                }
            }
            _ => index += 1,
        }
    }
    Err(ParseError {
        byte_offset: Some(template_start),
        message: "unterminated template interpolation".to_owned(),
    })
}

/// Return the byte offset immediately after the closing brace for `${` at
/// `marker_start`. The same scanner is used while lexing and parsing so nested
/// braces, comments, strings, and templates have one boundary definition.
pub(crate) fn template_interpolation_end(
    source: &str,
    marker_start: usize,
) -> Result<usize, ParseError> {
    if !source
        .as_bytes()
        .get(marker_start..)
        .is_some_and(|remaining| remaining.starts_with(b"${"))
    {
        return Err(ParseError {
            byte_offset: Some(marker_start),
            message: "expected template interpolation start `${`".to_owned(),
        });
    }
    skip_template_expression(source, marker_start + 2, marker_start)
}

fn is_identifier_start(character: char) -> bool {
    character == '_' || unicode_ident::is_xid_start(character)
}

fn is_identifier_continue(character: char) -> bool {
    unicode_ident::is_xid_continue(character)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn identifiers_and_literals_borrow_source_through_utf8_spans() {
        crate::isolate_test!(
            identifiers_and_literals_borrow_source_through_utf8_spans,
            __isolated_body_identifiers_and_literals_borrow_source_through_utf8_spans
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_identifiers_and_literals_borrow_source_through_utf8_spans() {
        let source = "let λ = 42; let ratio = 1.25e-2;";
        let tokens = tokenize(source).unwrap();
        let lambda = tokens
            .iter()
            .find(|token| token.text(source) == "λ")
            .unwrap();
        let integer = tokens
            .iter()
            .find(|token| token.text(source) == "42")
            .unwrap();
        let float = tokens
            .iter()
            .find(|token| token.text(source) == "1.25e-2")
            .unwrap();

        assert_eq!(lambda.kind, TokenKind::Identifier);
        assert_eq!(lambda.end - lambda.start, "λ".len());
        assert_eq!(integer.kind, TokenKind::Number(NumberKind::Integer));
        assert_eq!(float.kind, TokenKind::Number(NumberKind::Float));
        for token in &tokens {
            assert_eq!(token.text(source), &source[token.start..token.end]);
        }
    }

    #[test]
    fn maximal_munch_recognizes_vj_operators_without_copying_their_text() {
        crate::isolate_test!(
            maximal_munch_recognizes_vj_operators_without_copying_their_text,
            __isolated_body_maximal_munch_recognizes_vj_operators_without_copying_their_text
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_maximal_munch_recognizes_vj_operators_without_copying_their_text() {
        let source = "a -> b ?? c == d && !e";
        let tokens = tokenize(source).unwrap();
        let operators = tokens
            .iter()
            .filter(|token| token.kind == TokenKind::Operator)
            .map(|token| token.text(source))
            .collect::<Vec<_>>();

        assert_eq!(operators, ["->", "??", "==", "&&", "!"]);
    }

    #[test]
    fn nested_templates_and_comments_are_single_source_regions() {
        crate::isolate_test!(
            nested_templates_and_comments_are_single_source_regions,
            __isolated_body_nested_templates_and_comments_are_single_source_regions
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_nested_templates_and_comments_are_single_source_regions() {
        let source = "// ignored\nlet x =\n `a ${f({v: `b ${1}`})}`;";
        let tokens = tokenize(source).unwrap();
        let template = tokens
            .iter()
            .find(|token| token.kind == TokenKind::TemplateLiteral)
            .unwrap();

        assert!(template.newline_before);
        assert_eq!(template.text(source), "`a ${f({v: `b ${1}`})}`");
    }

    #[test]
    fn malformed_numbers_comments_strings_and_templates_fail_at_source_offsets() {
        crate::isolate_test!(
            malformed_numbers_comments_strings_and_templates_fail_at_source_offsets,
            __isolated_body_malformed_numbers_comments_strings_and_templates_fail_at_source_offsets
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_malformed_numbers_comments_strings_and_templates_fail_at_source_offsets() {
        for (source, expected) in [
            ("0x", "base-prefixed"),
            ("1_", "separators"),
            ("1suffix", "suffixes"),
            ("2e+", "exponent"),
            ("/* open", "block comment"),
            ("\"open", "quoted string"),
            ("`open", "template literal"),
            ("`${call()", "template interpolation"),
        ] {
            let error = tokenize(source).unwrap_err();
            assert!(error.byte_offset.is_some(), "{source}");
            assert!(error.message.contains(expected), "{source}: {error:?}");
        }
    }
}
