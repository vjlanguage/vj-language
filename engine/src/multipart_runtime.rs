//! Bounded multipart decoding for HTTP request owners.

use bytes::{Bytes, BytesMut};
use futures_util::stream;
use http::HeaderMap;
use http::header::{CONTENT_DISPOSITION, CONTENT_TYPE};
use mime::Mime;
use multer::{Constraints, Multipart, SizeLimit};

const MAX_PARTS: usize = 512;
const MAX_FILES: usize = 256;
const MAX_FIELDS: usize = 256;
const MAX_PART_HEADERS: usize = 32;
const MAX_PART_HEADER_BYTES: usize = 64 * 1024;
pub(crate) const MAX_PART_BYTES: usize = 10 * 1024 * 1024;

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
    reject_ambiguous_part_headers(&body, &boundary)?;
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
        // Parse disposition parameters at this boundary rather than relying on
        // multer's case-sensitive substring extraction. MIME parameter names
        // are case-insensitive, and RFC 7578 forbids filename*.
        let (field_name, file_name) = parse_disposition(field.headers())?;
        let mut part_content_types = field.headers().get_all(CONTENT_TYPE).iter();
        let content_type_header = part_content_types.next();
        if part_content_types.next().is_some() {
            return Err(MultipartError::Malformed);
        }
        let parsed_content_type = field.content_type();
        if content_type_header.is_some() != parsed_content_type.is_some() {
            return Err(MultipartError::Malformed);
        }
        if field.headers().contains_key("content-transfer-encoding") {
            return Err(MultipartError::Malformed);
        }
        let content_type =
            content_type_header.map(|value| crate::http_text::decode_latin1(value.as_bytes()));
        let charset = parsed_content_type
            .and_then(|value| value.get_param("charset"))
            .map(|charset| charset.as_str().to_owned());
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
            if field_name == "_charset_"
                && !crate::http_text::decode_utf8_replacement(&bytes).eq_ignore_ascii_case("utf-8")
                || charset.is_some_and(|charset| {
                    !charset.eq_ignore_ascii_case("utf-8") && !charset.eq_ignore_ascii_case("utf8")
                })
            {
                return Err(MultipartError::Malformed);
            }
            Some(crate::http_text::decode_utf8_replacement(&bytes))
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

fn reject_ambiguous_part_headers(body: &[u8], boundary: &str) -> Result<(), MultipartError> {
    // multer converts raw fields into HeaderMap with `insert`, which silently
    // replaces duplicate names. Inspect only enough framing to reject the two
    // semantic headers that the C++ decoder requires to be unique; multer
    // remains the multipart syntax and body parser.
    let marker = format!("--{boundary}");
    let delimiter = format!("\r\n{marker}");
    let marker = marker.as_bytes();
    let delimiter = delimiter.as_bytes();
    let mut cursor = 0;

    loop {
        let Some(rest) = body.get(cursor..) else {
            return Ok(());
        };
        let Some(rest) = rest.strip_prefix(marker) else {
            return Ok(());
        };
        cursor = body.len() - rest.len();
        if rest.starts_with(b"--") {
            return Ok(());
        }
        let mut padding = 0;
        while matches!(rest.get(padding), Some(b' ' | b'\t')) {
            padding += 1;
        }
        let Some(rest) = rest
            .get(padding..)
            .and_then(|rest| rest.strip_prefix(b"\r\n"))
        else {
            return Ok(());
        };
        cursor += padding + 2;

        let (headers, data_start) = if rest.starts_with(b"\r\n") {
            (&rest[..0], cursor + 2)
        } else if let Some(end) = find_bytes(rest, b"\r\n\r\n") {
            (&rest[..end], cursor + end + 4)
        } else {
            return Ok(());
        };
        if headers.len() > MAX_PART_HEADER_BYTES {
            return Err(MultipartError::Malformed);
        }

        let mut has_content_disposition = false;
        let mut has_content_type = false;
        let mut header_count = 0;
        for line in headers.split(|byte| *byte == b'\n') {
            let line = line.strip_suffix(b"\r").unwrap_or(line);
            if line.is_empty() {
                continue;
            }
            header_count += 1;
            if header_count > MAX_PART_HEADERS {
                return Err(MultipartError::Malformed);
            }
            let Some(colon) = line.iter().position(|byte| *byte == b':') else {
                continue;
            };
            let name = &line[..colon];
            if name.eq_ignore_ascii_case(CONTENT_DISPOSITION.as_str().as_bytes()) {
                if std::mem::replace(&mut has_content_disposition, true) {
                    return Err(MultipartError::Malformed);
                }
            } else if name.eq_ignore_ascii_case(CONTENT_TYPE.as_str().as_bytes())
                && std::mem::replace(&mut has_content_type, true)
            {
                return Err(MultipartError::Malformed);
            }
        }

        let Some(relative) = find_valid_delimiter(&body[data_start..], delimiter) else {
            return Ok(());
        };
        cursor = data_start + relative + 2;
    }
}

fn find_bytes(haystack: &[u8], needle: &[u8]) -> Option<usize> {
    haystack
        .windows(needle.len())
        .position(|window| window == needle)
}

fn find_valid_delimiter(body: &[u8], delimiter: &[u8]) -> Option<usize> {
    let mut search = 0;
    while let Some(relative) = find_bytes(&body[search..], delimiter) {
        let start = search + relative;
        let mut suffix = start + delimiter.len();
        let final_boundary = body.get(suffix..)?.starts_with(b"--");
        if final_boundary {
            suffix += 2;
        }
        while matches!(body.get(suffix), Some(b' ' | b'\t')) {
            suffix += 1;
        }
        if body
            .get(suffix..)
            .is_some_and(|rest| rest.starts_with(b"\r\n") || (final_boundary && rest.is_empty()))
        {
            return Some(start);
        }
        search = start + delimiter.len();
    }
    None
}

fn parse_disposition(headers: &HeaderMap) -> Result<(String, Option<String>), MultipartError> {
    let value = headers
        .get(CONTENT_DISPOSITION)
        .ok_or(MultipartError::Malformed)?
        .as_bytes();
    let value = crate::http_text::decode_utf8_replacement_without_bom(value);
    let (disposition, parameters) = value
        .split_once(';')
        .map_or((value.as_str(), ""), |(disposition, parameters)| {
            (disposition, parameters)
        });
    if !disposition.trim().eq_ignore_ascii_case("form-data") {
        return Err(MultipartError::Malformed);
    }
    // Disposition and media-type parameters use the same MIME grammar. Reuse
    // the maintained `mime` parser instead of duplicating token and quoting
    // rules in this Rust boundary.
    let parsed = format!("multipart/form-data;{parameters}")
        .parse::<Mime>()
        .map_err(|_| MultipartError::Malformed)?;

    let mut name = None;
    let mut filename = None;
    for (key, value) in parsed.params() {
        let key = key.as_str();
        let value = value.as_str().to_owned();
        match key {
            "name" => set_consistent_parameter(&mut name, value)?,
            "filename" => set_consistent_parameter(&mut filename, value)?,
            _ if key.starts_with("filename*") => {
                return Err(MultipartError::Malformed);
            }
            _ => {}
        }
    }

    let name = name.ok_or(MultipartError::Malformed)?;
    let filename = filename.map(|filename| {
        filename
            .rsplit(['/', '\\'])
            .next()
            .unwrap_or_default()
            .to_owned()
    });
    Ok((name, filename))
}

fn set_consistent_parameter(
    slot: &mut Option<String>,
    value: String,
) -> Result<(), MultipartError> {
    match slot {
        Some(previous) if previous != &value => Err(MultipartError::Malformed),
        Some(_) => Ok(()),
        None => {
            *slot = Some(value);
            Ok(())
        }
    }
}

#[cfg(test)]
mod disposition_tests {
    use http::HeaderMap;

    use super::{MultipartError, parse_disposition};

    fn headers(value: &'static str) -> HeaderMap {
        let mut headers = HeaderMap::new();
        headers.insert(
            http::header::CONTENT_DISPOSITION,
            http::HeaderValue::from_bytes(value.as_bytes()).unwrap(),
        );
        headers
    }

    #[test]
    fn disposition_parameters_are_case_insensitive_and_strip_paths() {
        assert_eq!(
            parse_disposition(&headers(
                r#"FORM-DATA; NAME="avatar"; FILENAME="dir\\photo.png""#
            )),
            Ok(("avatar".to_owned(), Some("photo.png".to_owned())))
        );
    }

    #[test]
    fn rejects_rfc7578_filename_star_and_conflicting_duplicate_parameters() {
        assert_eq!(
            parse_disposition(&headers(r#"form-data; name=x; filename*=utf-8''x"#)),
            Err(MultipartError::Malformed)
        );
        assert_eq!(
            parse_disposition(&headers(r#"form-data; name=x; NAME=y"#)),
            Err(MultipartError::Malformed)
        );
        assert_eq!(
            parse_disposition(&headers(r#"form-data; name=x; filename*0*=utf-8''x"#)),
            Err(MultipartError::Malformed)
        );
    }

    #[test]
    fn preserves_utf8_disposition_metadata() {
        assert_eq!(
            parse_disposition(&headers(
                r#"form-data; name="头像"; filename="目录/照片.png""#
            )),
            Ok(("头像".to_owned(), Some("照片.png".to_owned())))
        );
    }

    #[test]
    fn preserves_unknown_extended_parameters_without_treating_them_as_filename() {
        assert_eq!(
            parse_disposition(&headers(
                r#"form-data; name=x; creation-date*=utf-8''today"#
            )),
            Ok(("x".to_owned(), None))
        );
    }
}

#[cfg(test)]
mod tests {
    use bytes::Bytes;

    use super::{
        MAX_FIELDS, MAX_FILES, MAX_PART_BYTES, MAX_PART_HEADER_BYTES, MAX_PART_HEADERS, MAX_PARTS,
        MultipartError, parse,
    };

    const CONTENT_TYPE: &str = "multipart/form-data; boundary=VjBoundary";

    fn body(payload: &[u8]) -> Bytes {
        let mut bytes = b"--VjBoundary\r\nContent-Disposition: form-data; name=\"alt_text\"\r\n\r\nLogo\r\n--VjBoundary\r\nContent-Disposition: form-data; name=\"file\"; filename=\"logo.png\"\r\nContent-Type: image/png\r\n\r\n".to_vec();
        bytes.extend_from_slice(payload);
        bytes.extend_from_slice(b"\r\n--VjBoundary--\r\n");
        Bytes::from(bytes)
    }

    fn counted_parts(total: usize, files: usize) -> Bytes {
        let mut body = Vec::new();
        for index in 0..total {
            body.extend_from_slice(b"--VjBoundary\r\nContent-Disposition: form-data; name=x");
            if index < files {
                body.extend_from_slice(b"; filename=x.bin");
            }
            body.extend_from_slice(b"\r\n\r\nx\r\n");
        }
        body.extend_from_slice(b"--VjBoundary--\r\n");
        Bytes::from(body)
    }

    fn part_with_headers(header_count: usize, oversized: bool) -> Bytes {
        let mut body = b"--VjBoundary\r\nContent-Disposition: form-data; name=x\r\n".to_vec();
        for index in 1..header_count {
            body.extend_from_slice(format!("X-Test-{index}: value\r\n").as_bytes());
        }
        if oversized {
            body.extend_from_slice(b"X-Large: ");
            body.resize(body.len() + MAX_PART_HEADER_BYTES, b'a');
            body.extend_from_slice(b"\r\n");
        }
        body.extend_from_slice(b"\r\nx\r\n--VjBoundary--\r\n");
        Bytes::from(body)
    }

    #[tokio::test]
    async fn enforces_matching_part_file_and_field_count_limits() {
        assert_eq!(
            (MAX_PARTS, MAX_FILES, MAX_FIELDS, MAX_PART_BYTES),
            (512, 256, 256, 10 * 1024 * 1024)
        );
        let within_limits = parse(CONTENT_TYPE, counted_parts(512, 256), 1 << 20, 128)
            .await
            .unwrap();
        assert_eq!(within_limits.len(), 512);

        assert_eq!(
            parse(CONTENT_TYPE, counted_parts(513, 256), 1 << 20, 128).await,
            Err(MultipartError::TooManyParts)
        );
        assert_eq!(
            parse(CONTENT_TYPE, counted_parts(257, 257), 1 << 20, 128).await,
            Err(MultipartError::TooManyFiles)
        );
        assert_eq!(
            parse(CONTENT_TYPE, counted_parts(257, 0), 1 << 20, 128).await,
            Err(MultipartError::TooManyFields)
        );
    }

    #[tokio::test]
    async fn enforces_matching_multipart_header_count_and_byte_limits() {
        assert_eq!((MAX_PART_HEADERS, MAX_PART_HEADER_BYTES), (32, 64 * 1024));
        assert!(
            parse(CONTENT_TYPE, part_with_headers(32, false), 1 << 20, 128)
                .await
                .is_ok()
        );
        assert_eq!(
            parse(CONTENT_TYPE, part_with_headers(33, false), 1 << 20, 128).await,
            Err(MultipartError::Malformed)
        );
        assert_eq!(
            parse(CONTENT_TYPE, part_with_headers(2, true), 1 << 20, 128).await,
            Err(MultipartError::Malformed)
        );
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
    async fn replaces_invalid_text_utf8_in_text_fields() {
        let mut body =
            b"--VjBoundary\r\nContent-Disposition: form-data; name=\"field\"\r\n\r\n".to_vec();
        body.extend_from_slice(&[0xff, 0xfe]);
        body.extend_from_slice(b"\r\n--VjBoundary--\r\n");
        let parsed = parse(CONTENT_TYPE, Bytes::from(body), 1024, 128)
            .await
            .unwrap();
        assert_eq!(parsed.len(), 1);
        assert_eq!(parsed[0].text.as_deref(), Some("\u{fffd}\u{fffd}"));
        assert_eq!(parsed[0].bytes.as_ref(), &[0xff, 0xfe]);
    }

    #[tokio::test]
    async fn parses_case_insensitive_disposition_and_strips_filename_path() {
        let body = Bytes::from_static(
            b"--VjBoundary\r\nContent-Disposition: FORM-DATA; NAME=upload; FILENAME=\"dir\\\\photo.png\"\r\n\r\ndata\r\n--VjBoundary--\r\n",
        );
        let parsed = parse(CONTENT_TYPE, body, 1024, 128).await.unwrap();
        assert_eq!(parsed.len(), 1);
        assert_eq!(parsed[0].field_name, "upload");
        assert_eq!(parsed[0].file_name.as_deref(), Some("photo.png"));
        assert_eq!(parsed[0].text, None);
    }

    #[tokio::test]
    async fn rejects_rfc7578_filename_star_and_unsupported_text_charset() {
        let extended_filename = Bytes::from_static(
            b"--VjBoundary\r\nContent-Disposition: form-data; name=upload; filename*=utf-8''photo.png\r\n\r\ndata\r\n--VjBoundary--\r\n",
        );
        assert_eq!(
            parse(CONTENT_TYPE, extended_filename, 1024, 128).await,
            Err(MultipartError::Malformed)
        );

        let unsupported_charset = Bytes::from_static(
            b"--VjBoundary\r\nContent-Disposition: form-data; name=caption\r\nContent-Type: text/plain; charset=iso-8859-1\r\n\r\nhello\r\n--VjBoundary--\r\n",
        );
        assert_eq!(
            parse(CONTENT_TYPE, unsupported_charset, 1024, 128).await,
            Err(MultipartError::Malformed)
        );
    }

    #[tokio::test]
    async fn rejects_duplicate_disposition_and_content_type_headers() {
        let duplicate_disposition = Bytes::from_static(
            b"--VjBoundary\r\nContent-Disposition: form-data; name=first\r\nContent-Disposition: form-data; name=second\r\n\r\ndata\r\n--VjBoundary--\r\n",
        );
        assert_eq!(
            parse(CONTENT_TYPE, duplicate_disposition, 1024, 128).await,
            Err(MultipartError::Malformed)
        );

        let duplicate_content_type = Bytes::from_static(
            b"--VjBoundary\r\nContent-Disposition: form-data; name=field\r\nContent-Type: text/plain\r\nContent-Type: application/json\r\n\r\ndata\r\n--VjBoundary--\r\n",
        );
        assert_eq!(
            parse(CONTENT_TYPE, duplicate_content_type, 1024, 128).await,
            Err(MultipartError::Malformed)
        );
    }

    #[tokio::test]
    async fn rejects_deprecated_content_transfer_encoding_header() {
        let body = Bytes::from_static(
            b"--VjBoundary\r\nContent-Disposition: form-data; name=file; filename=file.bin\r\nContent-Transfer-Encoding: base64\r\n\r\nZGF0YQ==\r\n--VjBoundary--\r\n",
        );
        assert_eq!(
            parse(CONTENT_TYPE, body, 1024, 128).await,
            Err(MultipartError::Malformed)
        );
    }

    #[tokio::test]
    async fn rejects_charset_sentinel_for_unsupported_default_charset() {
        let body = Bytes::from_static(
            b"--VjBoundary\r\nContent-Disposition: form-data; name=_charset_\r\n\r\niso-8859-1\r\n--VjBoundary--\r\n",
        );
        assert_eq!(
            parse(CONTENT_TYPE, body, 1024, 128).await,
            Err(MultipartError::Malformed)
        );
    }

    #[tokio::test]
    async fn accepts_utf8_charset_sentinel_and_ignores_unknown_extended_parameter() {
        let body = Bytes::from_static(
            b"--VjBoundary\r\nContent-Disposition: form-data; name=_charset_; creation-date*=utf-8''today\r\n\r\nUTF-8\r\n--VjBoundary--\r\n",
        );
        let parsed = parse(CONTENT_TYPE, body, 1024, 128).await.unwrap();
        assert_eq!(parsed.len(), 1);
        assert_eq!(parsed[0].text.as_deref(), Some("UTF-8"));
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
