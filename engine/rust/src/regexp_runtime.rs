use std::ops::Range;
use std::sync::Arc;

use crate::execution::{HostCallContext, RuntimeValue};
use crate::types::ExternalNominalType;

pub(crate) fn key(name: &str) -> ExternalNominalType {
    ExternalNominalType {
        module: "std.regexpTypes".to_owned(),
        name: name.to_owned(),
    }
}

pub(crate) struct RegExp {
    regex: regress::Regex,
    source: String,
    flags: String,
    names: Vec<String>,
    last_index: i64,
}

impl RegExp {
    fn compile(source: &str, flags: &str) -> Result<Self, String> {
        const FLAGS: &str = "dgimsuvy";
        let mut canonical = String::new();
        for flag in FLAGS.chars() {
            if flags.contains(flag) {
                canonical.push(flag);
            }
        }
        if flags.len() != canonical.len() || (flags.contains('u') && flags.contains('v')) {
            return Err("invalid regular expression flags".to_owned());
        }
        let mut options = regress::Flags::from(flags);
        options.unicode |= options.unicode_sets;
        let regex = if options.unicode {
            regress::Regex::with_flags(source, options)
        } else {
            regress::Regex::from_unicode(source.encode_utf16().map(u32::from), options)
        }
        .map_err(|error| format!("invalid regular expression: {error}"))?;
        Ok(Self {
            regex,
            source: escaped_source(source, options.unicode_sets),
            flags: canonical,
            names: capture_names(source, options.unicode_sets),
            last_index: 0,
        })
    }

    fn tracks_index(&self) -> bool {
        self.flags.contains('g') || self.flags.contains('y')
    }

    fn find(&self, input: &[u16]) -> Option<regress::Match> {
        let mut start = if self.tracks_index() {
            usize::try_from(self.last_index.max(0)).ok()?
        } else {
            0
        };
        if start > input.len() {
            return None;
        }
        let found = if self.flags.contains('u') || self.flags.contains('v') {
            if start > 0
                && start < input.len()
                && (0xd800..=0xdbff).contains(&input[start - 1])
                && (0xdc00..=0xdfff).contains(&input[start])
            {
                start -= 1;
            }
            self.regex.find_from_utf16(input, start).next()
        } else {
            self.regex.find_from_ucs2(input, start).next()
        }?;
        (!self.flags.contains('y') || found.range.start == start).then_some(found)
    }
}

fn capture_names(source: &str, unicode_sets: bool) -> Vec<String> {
    let mut chars = source.chars().peekable();
    let mut depth = 0;
    let mut names = Vec::new();
    while let Some(character) = chars.next() {
        match character {
            '\\' => {
                chars.next();
            }
            '[' if unicode_sets || depth == 0 => depth += 1,
            ']' if depth != 0 => depth -= 1,
            '(' if depth == 0 => {
                if chars.next_if_eq(&'?').is_none() {
                    names.push(String::new());
                } else if chars.next_if_eq(&'<').is_some()
                    && !matches!(chars.peek(), Some('=' | '!'))
                {
                    let spelling: String = chars.by_ref().take_while(|ch| *ch != '>').collect();
                    names.push(decode_group_name(&spelling));
                }
            }
            _ => {}
        }
    }
    names
}

fn decode_group_name(spelling: &str) -> String {
    let mut input = spelling.chars();
    let mut units = Vec::new();
    while let Some(ch) = input.next() {
        if ch != '\\' {
            units.extend_from_slice(ch.encode_utf16(&mut [0; 2]));
            continue;
        }
        if input.next() != Some('u') {
            return spelling.to_owned();
        }
        let mut digits = input.by_ref().peekable();
        let radix = if digits.next_if_eq(&'{').is_some() {
            let scalar: String = digits.by_ref().take_while(|ch| *ch != '}').collect();
            u32::from_str_radix(&scalar, 16)
                .ok()
                .and_then(char::from_u32)
                .map(|ch| units.extend_from_slice(ch.encode_utf16(&mut [0; 2])))
        } else {
            let scalar: String = digits.by_ref().take(4).collect();
            u16::from_str_radix(&scalar, 16)
                .ok()
                .map(|unit| units.push(unit))
        };
        if radix.is_none() {
            return spelling.to_owned();
        }
    }
    String::from_utf16_lossy(&units)
}

fn escaped_source(source: &str, unicode_sets: bool) -> String {
    if source.is_empty() {
        return "(?:)".to_owned();
    }
    let mut result = String::new();
    let mut escaped = false;
    let mut depth = 0;
    for character in source.chars() {
        let line = match character {
            '\n' => Some("\\n"),
            '\r' => Some("\\r"),
            '\u{2028}' => Some("\\u2028"),
            '\u{2029}' => Some("\\u2029"),
            _ => None,
        };
        if let Some(line) = line {
            if escaped {
                result.pop();
            }
            result.push_str(line);
        } else {
            if !escaped {
                match character {
                    '[' if unicode_sets || depth == 0 => depth += 1,
                    ']' if depth != 0 => depth -= 1,
                    '/' if depth == 0 => result.push('\\'),
                    _ => {}
                }
            }
            result.push(character);
        }
        escaped = !escaped && character == '\\';
    }
    result
}

fn string(value: &str) -> RuntimeValue {
    RuntimeValue::String(Arc::from(value))
}

fn text(units: &[u16]) -> (RuntimeValue, RuntimeValue) {
    match String::from_utf16(units) {
        Ok(value) => (RuntimeValue::String(Arc::from(value)), RuntimeValue::Null),
        Err(_) => (
            RuntimeValue::String(Arc::from(String::from_utf16_lossy(units))),
            RuntimeValue::Array(Arc::new(
                units
                    .iter()
                    .map(|unit| RuntimeValue::Integer(i64::from(*unit)))
                    .collect(),
            )),
        ),
    }
}

fn span(units: &[u16], range: Option<Range<usize>>) -> [RuntimeValue; 4] {
    let Some(range) = range else {
        return std::array::from_fn(|_| RuntimeValue::Null);
    };
    let (display, code_units) = text(&units[range.clone()]);
    [
        display,
        RuntimeValue::Integer(range.start as i64),
        RuntimeValue::Integer(range.end as i64),
        code_units,
    ]
}

fn structure(
    context: &HostCallContext<'_>,
    name: &str,
    fields: impl IntoIterator<Item = (&'static str, RuntimeValue)>,
) -> Result<RuntimeValue, String> {
    let fields: Vec<_> = fields
        .into_iter()
        .map(|(name, value)| (name.to_owned(), value))
        .collect();
    context
        .external_struct_value(&key(name), &fields)
        .map_err(|error| format!("{error:?}"))
}

pub(crate) fn call(
    expressions: &mut Vec<RegExp>,
    ordinal: usize,
    arguments: &[RuntimeValue],
    context: &HostCallContext<'_>,
) -> Result<RuntimeValue, String> {
    if let (0, [RuntimeValue::String(source), RuntimeValue::String(flags)]) = (ordinal, arguments) {
        let declaration = context
            .external_nominal_declaration(&key("RegExpCompilation"))
            .ok_or_else(|| "missing RegExpCompilation type".to_owned())?;
        let (variant, payload) = match RegExp::compile(source, flags) {
            Ok(expression) => {
                let handle = structure(
                    context,
                    "RegExp",
                    [("token", RuntimeValue::Integer(expressions.len() as i64))],
                )?;
                expressions.push(expression);
                (0, handle)
            }
            Err(error) => (1, string(&error)),
        };
        return Ok(RuntimeValue::Enum {
            declaration,
            variant,
            payload: Arc::from([payload]),
        });
    }
    let Some(RuntimeValue::Struct {
        declaration,
        fields,
        ..
    }) = arguments.first()
    else {
        return Err("intrinsic.regexp expects a RegExp handle".to_owned());
    };
    if Some(*declaration) != context.external_nominal_declaration(&key("RegExp")) {
        return Err("intrinsic.regexp received the wrong handle type".to_owned());
    }
    let [(_, RuntimeValue::Integer(token))] = fields.as_ref() else {
        return Err("invalid RegExp handle".to_owned());
    };
    let expression = usize::try_from(*token)
        .ok()
        .and_then(|index| expressions.get_mut(index))
        .ok_or_else(|| "unknown RegExp handle".to_owned())?;
    match (ordinal, &arguments[1..]) {
        (1, [RuntimeValue::String(input)]) => {
            let units: Vec<_> = input.encode_utf16().collect();
            let Some(found) = expression.find(&units) else {
                if expression.tracks_index() {
                    expression.last_index = 0;
                }
                return Ok(RuntimeValue::Null);
            };
            let [display, start, end, code_units] = span(&units, Some(found.range.clone()));
            let captures = found
                .captures
                .into_iter()
                .enumerate()
                .map(|(index, range)| {
                    let [value, start, end, code_units] = span(&units, range);
                    structure(
                        context,
                        "RegExpCapture",
                        [
                            (
                                "name",
                                string(expression.names.get(index).map_or("", String::as_str)),
                            ),
                            ("value", value),
                            ("start", start),
                            ("end", end),
                            ("codeUnits", code_units),
                        ],
                    )
                })
                .collect::<Result<Vec<_>, _>>()?;
            let result = structure(
                context,
                "RegExpMatch",
                [
                    ("text", display),
                    ("start", start),
                    ("end", end),
                    ("captures", RuntimeValue::Array(Arc::new(captures))),
                    ("codeUnits", code_units),
                ],
            )?;
            if expression.tracks_index() {
                expression.last_index = found.range.end as i64;
            }
            Ok(result)
        }
        (2, []) => Ok(RuntimeValue::Integer(expression.last_index)),
        (3, [RuntimeValue::Integer(index)]) => {
            expression.last_index = *index;
            Ok(RuntimeValue::Null)
        }
        (4, []) => Ok(string(&expression.source)),
        (5, []) => Ok(string(&expression.flags)),
        _ => Err("invalid intrinsic.regexp operation".to_owned()),
    }
}
