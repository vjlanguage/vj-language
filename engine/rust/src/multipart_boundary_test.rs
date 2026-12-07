use bytes::Bytes;

use crate::multipart_runtime::{MultipartError, parse};

#[test]
fn multipart_boundary_obeys_rfc_2046_limits_and_character_set() {
    crate::isolated_test_process::run(
        "multipart_boundary_test",
        "multipart_boundary_test::multipart_boundary_obeys_rfc_2046_limits_and_character_set",
        || {
            let runtime = tokio::runtime::Builder::new_current_thread()
                .enable_all()
                .build()
                .expect("create isolated async runtime");

            for boundary in [
                "a".repeat(71),
                "bad@boundary".to_owned(),
                "bad ".to_owned(),
                String::new(),
            ] {
                let content_type = format!("multipart/form-data; boundary=\"{boundary}\"");
                let result = runtime.block_on(parse(&content_type, Bytes::new(), 1024, 128));
                assert_eq!(result, Err(MultipartError::InvalidContentType));
            }

            let conflicting_boundaries = "multipart/form-data; boundary=first; BOUNDARY=second";
            assert_eq!(
                runtime.block_on(parse(conflicting_boundaries, Bytes::new(), 1024, 128,)),
                Err(MultipartError::InvalidContentType)
            );

            for boundary in ["a".repeat(70), "internal space".to_owned()] {
                let content_type = format!("multipart/form-data; boundary=\"{boundary}\"");
                let body = format!(
                    "--{boundary}\r\nContent-Disposition: form-data; name=x\r\n\r\nvalue\r\n--{boundary}--\r\n"
                );
                let parts = runtime
                    .block_on(parse(&content_type, Bytes::from(body), 4096, 128))
                    .expect("valid RFC 2046 boundary is accepted");
                assert_eq!(parts.len(), 1);
                assert_eq!(parts[0].field_name, "x");
                assert_eq!(parts[0].text.as_deref(), Some("value"));
            }

            assert_eq!(
                runtime.block_on(parse(
                    "multipart/form-data; boundary=VjBoundary; BOUNDARY=VjBoundary",
                    Bytes::new(),
                    1024,
                    128,
                )),
                Err(MultipartError::InvalidContentType)
            );

            let conflicting_charset = Bytes::from_static(
                b"--VjBoundary\r\nContent-Disposition: form-data; name=x\r\nContent-Type: text/plain; charset=utf-8; CHARSET=iso-8859-1\r\n\r\nvalue\r\n--VjBoundary--\r\n",
            );
            assert_eq!(
                runtime.block_on(parse(
                    "multipart/form-data; boundary=VjBoundary",
                    conflicting_charset,
                    1024,
                    128,
                )),
                Err(MultipartError::Malformed)
            );

            let repeated_equal_charset = Bytes::from_static(
                b"--VjBoundary\r\nContent-Disposition: form-data; name=x\r\nContent-Type: text/plain; charset=utf-8; CHARSET=utf-8\r\n\r\nvalue\r\n--VjBoundary--\r\n",
            );
            assert_eq!(
                runtime.block_on(parse(
                    "multipart/form-data; boundary=VjBoundary",
                    repeated_equal_charset,
                    1024,
                    128,
                )),
                Err(MultipartError::Malformed)
            );

            let repeated_disposition_parameter = Bytes::from_static(
                b"--VjBoundary\r\nContent-Disposition: form-data; name=x; NAME=x\r\n\r\nvalue\r\n--VjBoundary--\r\n",
            );
            assert_eq!(
                runtime.block_on(parse(
                    "multipart/form-data; boundary=VjBoundary",
                    repeated_disposition_parameter,
                    1024,
                    128,
                )),
                Err(MultipartError::Malformed)
            );
        },
    );
}

#[test]
fn multipart_preamble_does_not_bypass_duplicate_header_rejection() {
    crate::isolated_test_process::run(
        "multipart_preamble_duplicate_headers_test",
        "multipart_boundary_test::multipart_preamble_does_not_bypass_duplicate_header_rejection",
        || {
            let runtime = tokio::runtime::Builder::new_current_thread()
                .enable_all()
                .build()
                .expect("create isolated async runtime");
            let valid_preamble = Bytes::from_static(
                b"preamble mentions --VjBoundary but is not a delimiter\r\n--VjBoundary\r\nContent-Disposition: form-data; name=field\r\n\r\nvalue\r\n--VjBoundary--\r\nepilogue",
            );
            let parsed = runtime
                .block_on(parse(
                    "multipart/form-data; boundary=VjBoundary",
                    valid_preamble,
                    1024,
                    128,
                ))
                .expect("RFC 2046 preamble and epilogue are ignored");
            assert_eq!(parsed.len(), 1);
            assert_eq!(parsed[0].field_name, "field");
            assert_eq!(parsed[0].text.as_deref(), Some("value"));

            let body = Bytes::from_static(
                b"preamble\r\n--VjBoundary\r\nContent-Disposition: form-data; name=first\r\nContent-Disposition: form-data; name=second\r\n\r\ndata\r\n--VjBoundary--\r\nepilogue",
            );
            assert_eq!(
                runtime.block_on(parse(
                    "multipart/form-data; boundary=VjBoundary",
                    body,
                    1024,
                    128,
                )),
                Err(MultipartError::Malformed)
            );
        },
    );
}
