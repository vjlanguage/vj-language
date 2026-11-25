use bytes::Bytes;

use crate::multipart_runtime::{MultipartError, parse};

#[test]
fn utf8_charset_aliases_follow_the_whatwg_label_table() {
    crate::isolated_test_process::run(
        "multipart_charset_test",
        "multipart_charset_test::utf8_charset_aliases_follow_the_whatwg_label_table",
        || {
            let runtime = tokio::runtime::Builder::new_current_thread()
                .enable_all()
                .build()
                .expect("create isolated async runtime");

            for label in [
                "unicode-1-1-utf-8",
                "unicode11utf8",
                "unicode20utf8",
                "utf-8",
                "utf8",
                "UTF8",
                "x-unicode20utf8",
            ] {
                let body = Bytes::from(format!(
                    "--VjBoundary\r\nContent-Disposition: form-data; name=_charset_\r\n\r\n{label}\r\n--VjBoundary--\r\n"
                ));
                let parsed = runtime
                    .block_on(parse(
                        "multipart/form-data; boundary=VjBoundary",
                        body,
                        1024,
                        128,
                    ))
                    .expect("WHATWG UTF-8 labels must select the supported UTF-8 default");
                assert_eq!(parsed.len(), 1);
                assert_eq!(parsed[0].text.as_deref(), Some(label));

                let body = Bytes::from(format!(
                    "--VjBoundary\r\nContent-Disposition: form-data; name=value\r\nContent-Type: text/plain; charset={label}\r\n\r\ntext\r\n--VjBoundary--\r\n"
                ));
                let parsed = runtime
                    .block_on(parse(
                        "multipart/form-data; boundary=VjBoundary",
                        body,
                        1024,
                        128,
                    ))
                    .expect("WHATWG UTF-8 labels must select the supported UTF-8 part charset");
                assert_eq!(parsed.len(), 1);
                assert_eq!(parsed[0].text.as_deref(), Some("text"));
            }

            let body = Bytes::from_static(
                b"--VjBoundary\r\nContent-Disposition: form-data; name=_charset_\r\n\r\n\t\n\x0c\rUTF8\x0c\n\r \r\n--VjBoundary--\r\n",
            );
            assert!(
                runtime
                    .block_on(parse(
                        "multipart/form-data; boundary=VjBoundary",
                        body,
                        1024,
                        128,
                    ))
                    .is_ok()
            );

            let body = Bytes::from_static(
                b"--VjBoundary\r\nContent-Disposition: form-data; name=value\r\nContent-Type: text/plain; charset=\" UTF8\t\"\r\n\r\ntext\r\n--VjBoundary--\r\n",
            );
            assert!(
                runtime
                    .block_on(parse(
                        "multipart/form-data; boundary=VjBoundary",
                        body,
                        1024,
                        128,
                    ))
                    .is_ok()
            );

            let unsupported = Bytes::from_static(
                b"--VjBoundary\r\nContent-Disposition: form-data; name=_charset_\r\n\r\niso-8859-1\r\n--VjBoundary--\r\n",
            );
            assert_eq!(
                runtime.block_on(parse(
                    "multipart/form-data; boundary=VjBoundary",
                    unsupported,
                    1024,
                    128,
                )),
                Err(MultipartError::Malformed)
            );
        },
    );
}
