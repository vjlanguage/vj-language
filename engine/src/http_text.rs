//! UTF-8 text and opaque HTTP metadata octet decoding.

pub(crate) fn decode_utf8_replacement(bytes: &[u8]) -> String {
    let bytes = bytes.strip_prefix(b"\xef\xbb\xbf").unwrap_or(bytes);
    decode_utf8_replacement_without_bom(bytes)
}

pub(crate) fn request_body_text(bytes: &[u8], is_multipart: bool) -> String {
    if is_multipart {
        String::new()
    } else {
        decode_utf8_replacement(bytes)
    }
}

pub(crate) fn decode_utf8_replacement_without_bom(bytes: &[u8]) -> String {
    encoding_rs::UTF_8
        .decode_without_bom_handling(bytes)
        .0
        .into_owned()
}

pub(crate) fn decode_latin1(bytes: &[u8]) -> String {
    bytes.iter().map(|byte| char::from(*byte)).collect()
}

#[cfg(test)]
mod tests {
    use super::{decode_latin1, decode_utf8_replacement, request_body_text};

    #[test]
    fn latin1_metadata_preserves_each_octet_as_a_scalar() {
        crate::isolated_test_process::run(
            "http-text-latin1_metadata_preserves_each_octet_as_a_scalar",
            "http_text::tests::latin1_metadata_preserves_each_octet_as_a_scalar",
            || {
                assert_eq!(decode_latin1(b"ASCII"), "ASCII");
                assert_eq!(decode_latin1(&[0x80, 0xff]), "\u{80}\u{ff}");
            },
        );
    }

    #[test]
    fn multipart_request_text_view_stays_empty_and_ordinary_text_is_decoded() {
        crate::isolated_test_process::run(
            "http-text-multipart_request_text_view_stays_empty_and_ordinary_text_is_decoded",
            "http_text::tests::multipart_request_text_view_stays_empty_and_ordinary_text_is_decoded",
            || {
                let body = b"--boundary\r\n\0\xff\r\n--boundary--";
                assert_eq!(request_body_text(body, true), "");
                assert_eq!(request_body_text(b"hello", false), "hello");
                assert_eq!(request_body_text(b"\xff", false), "\u{fffd}");
            },
        );
    }

    #[test]
    fn replacement_decoding_uses_whatwg_bom_handling() {
        crate::isolated_test_process::run(
            "http-text-replacement_decoding_uses_whatwg_bom_handling",
            "http_text::tests::replacement_decoding_uses_whatwg_bom_handling",
            || {
                let replacement = "\u{fffd}";
                assert_eq!(decode_utf8_replacement(b"a\0b"), "a\0b");
                assert_eq!(decode_utf8_replacement(b"\xe2\x82"), replacement);
                assert_eq!(
                    decode_utf8_replacement(b"\xe2\x82A"),
                    format!("{replacement}A")
                );
                assert_eq!(
                    decode_utf8_replacement(b"\xe1\x80A"),
                    format!("{replacement}A")
                );
                assert_eq!(
                    decode_utf8_replacement(b"\xe0\x80\x80"),
                    format!("{replacement}{replacement}{replacement}")
                );
                assert_eq!(
                    decode_utf8_replacement(b"\xed\xa0\x80"),
                    format!("{replacement}{replacement}{replacement}")
                );
                assert_eq!(
                    decode_utf8_replacement(b"\xf0\x80\x80\x80"),
                    format!("{replacement}{replacement}{replacement}{replacement}")
                );
                assert_eq!(decode_utf8_replacement(b"\xf0\x90\x80"), replacement);
                assert_eq!(
                    decode_utf8_replacement(b"\xf0\x90\x80A"),
                    format!("{replacement}A")
                );
                assert_eq!(
                    decode_utf8_replacement(b"\xf0\x90A\x80"),
                    format!("{replacement}A{replacement}")
                );
                assert_eq!(
                    decode_utf8_replacement(b"\xf4\x90\x80\x80"),
                    format!("{replacement}{replacement}{replacement}{replacement}")
                );
                assert_eq!(
                    decode_utf8_replacement(b"\xc0\xaf"),
                    format!("{replacement}{replacement}")
                );
                assert_eq!(
                    decode_utf8_replacement(b"\x80\xbf"),
                    format!("{replacement}{replacement}")
                );
                assert_eq!(decode_utf8_replacement(b"\xef\xbb\xbf"), "");
                assert_eq!(decode_utf8_replacement(b"\xef\xbb\xbfA"), "A");
                assert_eq!(decode_utf8_replacement(b"A\xef\xbb\xbf"), "A\u{feff}");
                assert_eq!(decode_utf8_replacement(b"\xfe\xff"), "\u{fffd}\u{fffd}");
                assert_eq!(decode_utf8_replacement(b"\xff\xfe"), "\u{fffd}\u{fffd}");
                assert_eq!(decode_utf8_replacement(b"\xf0\x9f\x98\x80"), "😀");
            },
        );
    }
}
