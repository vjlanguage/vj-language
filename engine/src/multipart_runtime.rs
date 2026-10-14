//! Bounded multipart decoding for HTTP request owners.

use bytes::{Bytes, BytesMut};
use futures_util::stream;
use multer::{Constraints, Multipart, SizeLimit};

const MAX_PARTS: usize = 512;
const MAX_FILES: usize = 256;
const MAX_FIELDS: usize = 256;

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct MultipartPart {
    pub field_name: String,
    pub file_name: Option<String>,
    pub content_type: Option<String>,
    pub text: Option<String>,
    pub bytes: Bytes,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum MultipartError {
    InvalidContentType,
    Malformed,
    InvalidUtf8Field,
    TooManyParts,
    TooManyFiles,
    TooManyFields,
    FieldTooLarge,
    FileTooLarge,
    BodyTooLarge,
}

/// Parse a bounded multipart body and preserve each file byte exactly.
pub async fn parse(
    content_type: &str,
    body: Bytes,
    max_body_bytes: usize,
    max_part_bytes: usize,
) -> Result<Vec<MultipartPart>, MultipartError> {
    if body.len() > max_body_bytes {
        return Err(MultipartError::BodyTooLarge);
    }
    let boundary =
        multer::parse_boundary(content_type).map_err(|_| MultipartError::InvalidContentType)?;
    let chunks = stream::once(async move { Ok::<Bytes, std::convert::Infallible>(body) });
    let limits = SizeLimit::new()
        .whole_stream(max_body_bytes as u64)
        .per_field(max_part_bytes as u64);
    let mut multipart =
        Multipart::with_constraints(chunks, boundary, Constraints::new().size_limit(limits));
    let mut parts = Vec::new();
    let mut files = 0;
    let mut fields = 0;

    loop {
        let Some(mut field) = multipart.next_field().await.map_err(map_parser_error)? else {
            break;
        };
        if parts.len() == MAX_PARTS {
            return Err(MultipartError::TooManyParts);
        }
        let field_name = field.name().ok_or(MultipartError::Malformed)?.to_owned();
        let file_name = field.file_name().map(str::to_owned);
        let content_type = field.content_type().map(|value| value.to_string());
        if file_name.is_some() {
            files += 1;
            if files > MAX_FILES {
                return Err(MultipartError::TooManyFiles);
            }
        } else {
            fields += 1;
            if fields > MAX_FIELDS {
                return Err(MultipartError::TooManyFields);
            }
        }

        let mut data = BytesMut::new();
        while let Some(chunk) = match field.chunk().await {
            Ok(chunk) => chunk,
            Err(multer::Error::FieldSizeExceeded { .. }) if file_name.is_some() => {
                return Err(MultipartError::FileTooLarge);
            }
            Err(error) => return Err(map_parser_error(error)),
        } {
            if data.len().saturating_add(chunk.len()) > max_part_bytes {
                return Err(MultipartError::FieldTooLarge);
            }
            data.extend_from_slice(&chunk);
        }
        let bytes = data.freeze();
        let text = if file_name.is_none() {
            Some(
                std::str::from_utf8(&bytes)
                    .map_err(|_| MultipartError::InvalidUtf8Field)?
                    .to_owned(),
            )
        } else {
            None
        };
        parts.push(MultipartPart {
            field_name,
            file_name,
            content_type,
            text,
            bytes,
        });
    }
    Ok(parts)
}

fn map_parser_error(error: multer::Error) -> MultipartError {
    match error {
        multer::Error::FieldSizeExceeded { .. } => MultipartError::FieldTooLarge,
        multer::Error::StreamSizeExceeded { .. } => MultipartError::BodyTooLarge,
        _ => MultipartError::Malformed,
    }
}

#[cfg(test)]
mod tests {
    use bytes::Bytes;

    use super::{MultipartError, parse};

    const CONTENT_TYPE: &str = "multipart/form-data; boundary=VjBoundary";

    fn body(payload: &[u8]) -> Bytes {
        let mut bytes = b"--VjBoundary\r\nContent-Disposition: form-data; name=\"alt_text\"\r\n\r\nLogo\r\n--VjBoundary\r\nContent-Disposition: form-data; name=\"file\"; filename=\"logo.png\"\r\nContent-Type: image/png\r\n\r\n".to_vec();
        bytes.extend_from_slice(payload);
        bytes.extend_from_slice(b"\r\n--VjBoundary--\r\n");
        Bytes::from(bytes)
    }

    #[tokio::test]
    async fn preserves_binary_file_bytes_and_field_order() {
        let input = [0, 0xff, 0, b'P', b'N', b'G', b'\r', b'\n', 0x80];
        let parsed = parse(CONTENT_TYPE, body(&input), 1024, 128).await.unwrap();
        assert_eq!(parsed.len(), 2);
        assert_eq!(parsed[0].field_name, "alt_text");
        assert_eq!(parsed[0].text.as_deref(), Some("Logo"));
        assert_eq!(parsed[1].field_name, "file");
        assert_eq!(parsed[1].file_name.as_deref(), Some("logo.png"));
        assert_eq!(parsed[1].content_type.as_deref(), Some("image/png"));
        assert_eq!(parsed[1].bytes.as_ref(), input);
        assert_eq!(parsed[1].text, None);
    }

    #[tokio::test]
    async fn rejects_invalid_text_utf8() {
        let mut body =
            b"--VjBoundary\r\nContent-Disposition: form-data; name=\"field\"\r\n\r\n".to_vec();
        body.extend_from_slice(&[0xff, 0xfe]);
        body.extend_from_slice(b"\r\n--VjBoundary--\r\n");
        assert_eq!(
            parse(CONTENT_TYPE, Bytes::from(body), 1024, 128).await,
            Err(MultipartError::InvalidUtf8Field)
        );
    }

    #[tokio::test]
    async fn rejects_body_and_part_size_limits() {
        let input = body(b"123456789");
        assert_eq!(
            parse(CONTENT_TYPE, input.clone(), input.len() - 1, 128).await,
            Err(MultipartError::BodyTooLarge)
        );
        assert_eq!(
            parse(CONTENT_TYPE, input, 1024, 4).await,
            Err(MultipartError::FileTooLarge)
        );
        let field_body = Bytes::from_static(
            b"--VjBoundary\r\nContent-Disposition: form-data; name=\"alt_text\"\r\n\r\n12345\r\n--VjBoundary--\r\n",
        );
        assert_eq!(
            parse(CONTENT_TYPE, field_body, 1024, 4).await,
            Err(MultipartError::FieldTooLarge)
        );
    }

    #[tokio::test]
    async fn rejects_invalid_content_type_and_malformed_body() {
        assert_eq!(
            parse("application/json", Bytes::new(), 1024, 128).await,
            Err(MultipartError::InvalidContentType)
        );
        assert_eq!(
            parse(
                CONTENT_TYPE,
                Bytes::from_static(b"not multipart"),
                1024,
                128
            )
            .await,
            Err(MultipartError::Malformed)
        );
    }
}
