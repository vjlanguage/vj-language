//! Request content-coding policy for the HTTP transports.

use http::HeaderMap;
use http::header::CONTENT_ENCODING;

pub(crate) fn supports_request_content_encoding(headers: &HeaderMap) -> bool {
    let mut values = headers.get_all(CONTENT_ENCODING).iter();
    let Some(value) = values.next() else {
        return true;
    };
    if values.next().is_some() {
        return false;
    }
    trim_ows(value.as_bytes()).eq_ignore_ascii_case(b"identity")
}

fn trim_ows(mut value: &[u8]) -> &[u8] {
    while matches!(value.first(), Some(b' ' | b'\t')) {
        value = &value[1..];
    }
    while matches!(value.last(), Some(b' ' | b'\t')) {
        value = &value[..value.len() - 1];
    }
    value
}

#[cfg(test)]
mod tests {
    use super::supports_request_content_encoding;
    use http::HeaderMap;
    use http::header::{CONTENT_ENCODING, HeaderValue};

    #[test]
    fn accepts_absent_or_single_identity_coding() {
        crate::isolated_test_process::run(
            "http-content-encoding-accepts_absent_or_single_identity_coding",
            "http_content_encoding::tests::accepts_absent_or_single_identity_coding",
            || {
                assert!(supports_request_content_encoding(&HeaderMap::new()));

                let mut headers = HeaderMap::new();
                headers.append(CONTENT_ENCODING, HeaderValue::from_static(" \tIdEnTiTy\t "));
                assert!(supports_request_content_encoding(&headers));
            },
        );
    }

    #[test]
    fn rejects_unsupported_or_duplicate_content_codings() {
        crate::isolated_test_process::run(
            "http-content-encoding-rejects_unsupported_or_duplicate_content_codings",
            "http_content_encoding::tests::rejects_unsupported_or_duplicate_content_codings",
            || {
                let mut unsupported = HeaderMap::new();
                unsupported.append(CONTENT_ENCODING, HeaderValue::from_static("gzip"));
                assert!(!supports_request_content_encoding(&unsupported));

                let mut coding_list = HeaderMap::new();
                coding_list.append(CONTENT_ENCODING, HeaderValue::from_static("gzip, identity"));
                assert!(!supports_request_content_encoding(&coding_list));

                let mut empty = HeaderMap::new();
                empty.append(CONTENT_ENCODING, HeaderValue::from_static(""));
                assert!(!supports_request_content_encoding(&empty));

                let mut duplicate = HeaderMap::new();
                duplicate.append(CONTENT_ENCODING, HeaderValue::from_static("identity"));
                duplicate.append(CONTENT_ENCODING, HeaderValue::from_static("identity"));
                assert!(!supports_request_content_encoding(&duplicate));
            },
        );
    }
}
