//! Validate response headers before the transport performs file side effects.

use std::io;

use http::header::{CONTENT_LENGTH, CONTENT_TYPE, DATE, HeaderName, HeaderValue, TRANSFER_ENCODING};

pub(crate) fn validate(
    headers: &[(String, String)],
) -> Result<Vec<(HeaderName, HeaderValue)>, io::Error> {
    let mut validated = Vec::with_capacity(headers.len());
    let mut has_content_type = false;

    for (name, value) in headers {
        let name =
            HeaderName::from_bytes(name.as_bytes()).map_err(|_| invalid_response_header())?;
        let value =
            HeaderValue::from_bytes(value.as_bytes()).map_err(|_| invalid_response_header())?;

        if name == CONTENT_LENGTH || name == TRANSFER_ENCODING || name == DATE {
            return Err(invalid_response_header());
        }
        if name == CONTENT_TYPE {
            if has_content_type {
                return Err(invalid_response_header());
            }
            has_content_type = true;
        }
        validated.push((name, value));
    }

    Ok(validated)
}

fn invalid_response_header() -> io::Error {
    io::Error::new(
        io::ErrorKind::InvalidInput,
        "HTTP response header or framing ownership is invalid",
    )
}

#[cfg(test)]
mod tests {
    use super::validate;
    use std::io::ErrorKind;

    #[test]
    fn transport_owned_framing_fields_are_rejected() {
        crate::isolated_test_process::run(
            "http-response-headers-transport_owned_framing_fields_are_rejected",
            "http_response_headers::tests::transport_owned_framing_fields_are_rejected",
            || {
                let content_length = vec![("content-length".to_owned(), "12".to_owned())];
                assert_eq!(
                    validate(&content_length).unwrap_err().kind(),
                    ErrorKind::InvalidInput
                );

                let transfer_encoding =
                    vec![("transfer-encoding".to_owned(), "chunked".to_owned())];
                assert_eq!(
                    validate(&transfer_encoding).unwrap_err().kind(),
                    ErrorKind::InvalidInput
                );
            },
        );
    }

    #[test]
    fn caller_content_length_is_rejected_even_for_head_responses() {
        crate::isolated_test_process::run(
            "http-response-headers-caller_content_length_is_rejected_even_for_head_responses",
            "http_response_headers::tests::caller_content_length_is_rejected_even_for_head_responses",
            || {
                let content_length = vec![("content-length".to_owned(), "12".to_owned())];
                assert_eq!(
                    validate(&content_length).unwrap_err().kind(),
                    ErrorKind::InvalidInput
                );
            },
        );
    }

    #[test]
    fn duplicate_content_type_is_rejected() {
        crate::isolated_test_process::run(
            "http-response-headers-duplicate_content_type_is_rejected",
            "http_response_headers::tests::duplicate_content_type_is_rejected",
            || {
                let headers = vec![
                    ("content-type".to_owned(), "text/plain".to_owned()),
                    ("Content-Type".to_owned(), "application/json".to_owned()),
                ];
                assert_eq!(validate(&headers).unwrap_err().kind(), ErrorKind::InvalidInput);
            },
        );
    }

    #[test]
    fn malformed_header_fields_are_rejected() {
        crate::isolated_test_process::run(
            "http-response-headers-malformed_header_fields_are_rejected",
            "http_response_headers::tests::malformed_header_fields_are_rejected",
            || {
                let utf8_value = vec![("x-text".to_owned(), "雪".to_owned())];
                assert!(validate(&utf8_value).is_ok());

                let tab_value = vec![("x-text".to_owned(), "a\tb".to_owned())];
                assert!(validate(&tab_value).is_ok());

                let invalid_name = vec![("bad name".to_owned(), "value".to_owned())];
                assert_eq!(
                    validate(&invalid_name).unwrap_err().kind(),
                    ErrorKind::InvalidInput
                );

                let invalid_value = vec![("x-test".to_owned(), "bad\nvalue".to_owned())];
                assert_eq!(
                    validate(&invalid_value).unwrap_err().kind(),
                    ErrorKind::InvalidInput
                );
            },
        );
    }

    #[test]
    fn duplicate_fields_preserve_values() {
        crate::isolated_test_process::run(
            "http-response-headers-duplicate_fields_preserve_values",
            "http_response_headers::tests::duplicate_fields_preserve_values",
            || {
                let repeated_fields = vec![
                    ("X-Repeated".to_owned(), "first".to_owned()),
                    ("Set-Cookie".to_owned(), "a=1".to_owned()),
                    ("x-repeated".to_owned(), "second".to_owned()),
                    ("set-cookie".to_owned(), "b=2".to_owned()),
                ];
                let validated = validate(&repeated_fields).unwrap();
                let repeated: Vec<&str> = validated
                    .iter()
                    .filter(|(name, _)| name.as_str() == "x-repeated")
                    .map(|(_, value)| value.to_str().unwrap())
                    .collect();
                let cookies: Vec<&str> = validated
                    .iter()
                    .filter(|(name, _)| name.as_str() == "set-cookie")
                    .map(|(_, value)| value.to_str().unwrap())
                    .collect();
                assert_eq!(repeated, vec!["first", "second"]);
                assert_eq!(cookies, vec!["a=1", "b=2"]);

                let mut many_unique_headers: Vec<(String, String)> = (0..4096)
                    .map(|index| (format!("x-{index}"), "value".to_owned()))
                    .collect();
                assert!(validate(&many_unique_headers).is_ok());

                many_unique_headers.push(("X-0".to_owned(), "duplicate".to_owned()));
                assert!(validate(&many_unique_headers).is_ok());
            },
        );
    }

    #[test]
    fn transport_generated_metadata_cannot_be_overridden() {
        crate::isolated_test_process::run(
            "http-response-headers-transport_generated_metadata_cannot_be_overridden",
            "http_response_headers::tests::transport_generated_metadata_cannot_be_overridden",
            || {
                let header = vec![("Date".to_owned(), "caller-value".to_owned())];
                assert_eq!(
                    validate(&header).unwrap_err().kind(),
                    ErrorKind::InvalidInput
                );
            },
        );
    }

    #[test]
    fn uwebsockets_is_not_transport_owned() {
        crate::isolated_test_process::run(
            "http-response-headers-uwebsockets_is_not_transport_owned",
            "http_response_headers::tests::uwebsockets_is_not_transport_owned",
            || {
                let header = vec![("uWebSockets".to_owned(), "caller-value".to_owned())];
                assert_eq!(validate(&header).unwrap().len(), 1);
            },
        );
    }
}
