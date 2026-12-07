//! URL intrinsic decoding with the WHATWG form-urlencoded parser.

pub(crate) fn parse_query_pairs(query: &str) -> Vec<(String, String)> {
    let query = query.strip_prefix('?').unwrap_or(query);
    form_urlencoded::parse(query.as_bytes())
        .map(|(name, value)| (name.into_owned(), value.into_owned()))
        .collect()
}

pub(crate) fn decode_path_segment(segment: &str) -> Option<String> {
    let bytes = segment.as_bytes();
    let mut decoded = Vec::with_capacity(bytes.len());
    let mut index = 0;
    while index < bytes.len() {
        if bytes[index] != b'%' {
            decoded.push(bytes[index]);
            index += 1;
            continue;
        }
        let high = *bytes.get(index + 1)?;
        let low = *bytes.get(index + 2)?;
        decoded.push(
            hex_digit(high)?
                .checked_mul(16)?
                .checked_add(hex_digit(low)?)?,
        );
        index += 3;
    }
    String::from_utf8(decoded).ok()
}

fn hex_digit(byte: u8) -> Option<u8> {
    match byte {
        b'0'..=b'9' => Some(byte - b'0'),
        b'a'..=b'f' => Some(byte - b'a' + 10),
        b'A'..=b'F' => Some(byte - b'A' + 10),
        _ => None,
    }
}

#[cfg(test)]
mod tests {
    use super::{decode_path_segment, parse_query_pairs};

    #[test]
    fn query_pairs_follow_whatwg_form_decoding() {
        crate::isolate_test!(
            query_pairs_follow_whatwg_form_decoding,
            __isolated_body_query_pairs_follow_whatwg_form_decoding
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_query_pairs_follow_whatwg_form_decoding() {
        assert_eq!(
            parse_query_pairs(
                "?a=one&a=two&space=x+y&utf=%C3%A9&bad=%E0%A4&literal=%ZZ&eq=x=y&&empty&bom=%EF%BB%BF"
            ),
            vec![
                ("a".to_owned(), "one".to_owned()),
                ("a".to_owned(), "two".to_owned()),
                ("space".to_owned(), "x y".to_owned()),
                ("utf".to_owned(), "é".to_owned()),
                ("bad".to_owned(), "�".to_owned()),
                ("literal".to_owned(), "%ZZ".to_owned()),
                ("eq".to_owned(), "x=y".to_owned()),
                ("empty".to_owned(), String::new()),
                ("bom".to_owned(), "\u{feff}".to_owned()),
            ]
        );
        assert!(parse_query_pairs("").is_empty());
    }

    #[test]
    fn path_segments_require_valid_percent_escapes_and_utf8() {
        crate::isolate_test!(
            path_segments_require_valid_percent_escapes_and_utf8,
            __isolated_body_path_segments_require_valid_percent_escapes_and_utf8
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_path_segments_require_valid_percent_escapes_and_utf8() {
        let valid = [
            ("a+b%20%C3%A9", "a+b é"),
            ("%2B%252F", "+%2F"),
            ("raw+plus", "raw+plus"),
            ("é", "é"),
        ];
        for (encoded, expected) in valid {
            assert_eq!(decode_path_segment(encoded).as_deref(), Some(expected));
        }

        let invalid = [
            "%",
            "%ZZ",
            "%ED%A0%80",
            "%F0%9F",
            "%C0%AF",
            "%E0%80%AF",
            "%F4%90%80%80",
        ];
        for encoded in invalid {
            assert_eq!(decode_path_segment(encoded), None, "{encoded:?}");
        }
    }
}
