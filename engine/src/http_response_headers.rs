//! Validate response headers before the transport performs file side effects.

use std::io;

use http::header::{CONTENT_LENGTH, HeaderName, HeaderValue, TRANSFER_ENCODING};

pub(crate) fn validate(
    headers: &[(String, String)],
) -> Result<Vec<(HeaderName, HeaderValue)>, io::Error> {
    let mut validated = Vec::with_capacity(headers.len());

    for (name, value) in headers {
        let name =
            HeaderName::from_bytes(name.as_bytes()).map_err(|_| invalid_response_header())?;
        let value = HeaderValue::from_str(value).map_err(|_| invalid_response_header())?;

        if name == CONTENT_LENGTH || name == TRANSFER_ENCODING {
            return Err(invalid_response_header());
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
        let content_length = vec![("content-length".to_owned(), "12".to_owned())];
        assert_eq!(
            validate(&content_length)
                .unwrap_err()
                .kind(),
            ErrorKind::InvalidInput
        );

        let transfer_encoding = vec![("transfer-encoding".to_owned(), "chunked".to_owned())];
        assert_eq!(
            validate(&transfer_encoding)
                .unwrap_err()
                .kind(),
            ErrorKind::InvalidInput
        );
    }

    #[test]
    fn caller_content_length_is_rejected_even_for_head_responses() {
        let content_length = vec![("content-length".to_owned(), "12".to_owned())];
        assert_eq!(
            validate(&content_length).unwrap_err().kind(),
            ErrorKind::InvalidInput
        );
    }

    #[test]
    fn malformed_header_fields_are_rejected() {
        let utf8_value = vec![("x-text".to_owned(), "雪".to_owned())];
        assert!(validate(&utf8_value).is_ok());

        let invalid_name = vec![("bad name".to_owned(), "value".to_owned())];
        assert_eq!(
            validate(&invalid_name)
                .unwrap_err()
                .kind(),
            ErrorKind::InvalidInput
        );

        let invalid_value = vec![("x-test".to_owned(), "bad\nvalue".to_owned())];
        assert_eq!(
            validate(&invalid_value)
                .unwrap_err()
                .kind(),
            ErrorKind::InvalidInput
        );
    }
}
