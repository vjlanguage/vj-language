//! Validate the HTTP/1 request framing subset implemented by both transports.

use http::HeaderMap;
use http::header::{CONTENT_LENGTH, HOST, TRANSFER_ENCODING};

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) enum RequestFramingError {
    MissingOrDuplicateHost,
    InvalidContentLength,
    UnsupportedTransferEncoding,
    ConflictingFraming,
}

pub(crate) fn validate(headers: &HeaderMap) -> Result<(), RequestFramingError> {
    let mut hosts = headers.get_all(HOST).iter();
    let Some(host) = hosts.next() else {
        return Err(RequestFramingError::MissingOrDuplicateHost);
    };
    if hosts.next().is_some() || trim_ows(host.as_bytes()).is_empty() {
        return Err(RequestFramingError::MissingOrDuplicateHost);
    }

    let mut content_length = None;
    for value in headers.get_all(CONTENT_LENGTH).iter() {
        if content_length.is_some() {
            return Err(RequestFramingError::InvalidContentLength);
        }
        let item = trim_ows(value.as_bytes());
        if item.is_empty() || !item.iter().all(u8::is_ascii_digit) {
            return Err(RequestFramingError::InvalidContentLength);
        }
        let parsed = item.iter().try_fold(0_u64, |number, byte| {
            number.checked_mul(10)?.checked_add(u64::from(*byte - b'0'))
        });
        content_length = Some(parsed.ok_or(RequestFramingError::InvalidContentLength)?);
    }

    let mut transfer_encodings = headers.get_all(TRANSFER_ENCODING).iter();
    let transfer_encoding = transfer_encodings.next();
    if transfer_encodings.next().is_some()
        || transfer_encoding
            .is_some_and(|value| !eq_ascii_ignore_case(trim_ows(value.as_bytes()), b"chunked"))
    {
        return Err(RequestFramingError::UnsupportedTransferEncoding);
    }
    if content_length.is_some() && transfer_encoding.is_some() {
        return Err(RequestFramingError::ConflictingFraming);
    }
    Ok(())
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

fn eq_ascii_ignore_case(left: &[u8], right: &[u8]) -> bool {
    left.len() == right.len()
        && left
            .iter()
            .zip(right)
            .all(|(left, right)| left.eq_ignore_ascii_case(right))
}

#[cfg(test)]
mod tests {
    use super::{RequestFramingError, validate};
    use http::HeaderMap;
    use http::header::{CONTENT_LENGTH, HOST, HeaderValue, TRANSFER_ENCODING};

    fn headers() -> HeaderMap {
        let mut headers = HeaderMap::new();
        headers.append(HOST, HeaderValue::from_static("example.test"));
        headers
    }

    #[test]
    fn accepts_unambiguous_http11_framing() {
        assert_eq!(validate(&headers()), Ok(()));
        let mut content_length = headers();
        content_length.append(CONTENT_LENGTH, HeaderValue::from_static("4"));
        assert_eq!(validate(&content_length), Ok(()));

        let mut chunked = headers();
        chunked.append(TRANSFER_ENCODING, HeaderValue::from_static(" Chunked\t"));
        assert_eq!(validate(&chunked), Ok(()));
    }

    #[test]
    fn rejects_ambiguous_or_unsupported_framing_before_body_consumption() {
        let missing_host = HeaderMap::new();
        assert_eq!(
            validate(&missing_host),
            Err(RequestFramingError::MissingOrDuplicateHost)
        );

        let mut duplicate_host = headers();
        duplicate_host.append(HOST, HeaderValue::from_static("other.test"));
        assert_eq!(
            validate(&duplicate_host),
            Err(RequestFramingError::MissingOrDuplicateHost)
        );

        let mut duplicate_lengths = headers();
        duplicate_lengths.append(CONTENT_LENGTH, HeaderValue::from_static("4"));
        duplicate_lengths.append(CONTENT_LENGTH, HeaderValue::from_static("4"));
        assert_eq!(
            validate(&duplicate_lengths),
            Err(RequestFramingError::InvalidContentLength)
        );

        let mut invalid_length = headers();
        invalid_length.append(CONTENT_LENGTH, HeaderValue::from_static("4, 5"));
        assert_eq!(
            validate(&invalid_length),
            Err(RequestFramingError::InvalidContentLength)
        );

        let mut duplicate_transfer = headers();
        duplicate_transfer.append(TRANSFER_ENCODING, HeaderValue::from_static("chunked"));
        duplicate_transfer.append(TRANSFER_ENCODING, HeaderValue::from_static("chunked"));
        assert_eq!(
            validate(&duplicate_transfer),
            Err(RequestFramingError::UnsupportedTransferEncoding)
        );

        let mut unsupported_transfer = headers();
        unsupported_transfer.append(TRANSFER_ENCODING, HeaderValue::from_static("gzip, chunked"));
        assert_eq!(
            validate(&unsupported_transfer),
            Err(RequestFramingError::UnsupportedTransferEncoding)
        );

        let mut conflicting_framing = headers();
        conflicting_framing.append(CONTENT_LENGTH, HeaderValue::from_static("4"));
        conflicting_framing.append(TRANSFER_ENCODING, HeaderValue::from_static("chunked"));
        assert_eq!(
            validate(&conflicting_framing),
            Err(RequestFramingError::ConflictingFraming)
        );
    }
}
