//! Normalize supported HTTP/1 request-target forms at the transport boundary.

use http::Uri;

#[derive(Clone, Debug, Eq, PartialEq)]
pub(crate) struct HttpRequestTarget {
    pub(crate) path: String,
    pub(crate) query: String,
    pub(crate) effective_authority: Option<String>,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) enum RequestTargetError {
    InvalidForm,
    UnsupportedScheme,
    InvalidAuthority,
}

fn is_uri_component(value: &str, query: bool) -> bool {
    let bytes = value.as_bytes();
    let mut index = 0;
    while index < bytes.len() {
        let byte = bytes[index];
        if byte.is_ascii_alphanumeric()
            || matches!(byte, b'-' | b'.' | b'_' | b'~')
            || matches!(
                byte,
                b'!' | b'$' | b'&' | b'\'' | b'(' | b')' | b'*' | b'+' | b',' | b';' | b'='
            )
            || matches!(byte, b':' | b'@' | b'/')
            || (query && byte == b'?')
        {
            index += 1;
            continue;
        }
        if byte == b'%'
            && index + 2 < bytes.len()
            && bytes[index + 1].is_ascii_hexdigit()
            && bytes[index + 2].is_ascii_hexdigit()
        {
            index += 3;
            continue;
        }
        return false;
    }
    true
}

pub(crate) fn parse(uri: &Uri) -> Result<HttpRequestTarget, RequestTargetError> {
    match (uri.scheme_str(), uri.authority()) {
        (Some(scheme), Some(authority)) => {
            if !scheme.eq_ignore_ascii_case("http") && !scheme.eq_ignore_ascii_case("https") {
                return Err(RequestTargetError::UnsupportedScheme);
            }
            if !crate::http_host_authority::is_valid_http_host_authority(
                authority.as_str().as_bytes(),
            ) {
                return Err(RequestTargetError::InvalidAuthority);
            }
            let path = uri.path();
            let path = if path.is_empty() { "/" } else { path };
            let query = uri.query().unwrap_or("");
            if !path.starts_with('/')
                || !is_uri_component(path, false)
                || !is_uri_component(query, true)
            {
                return Err(RequestTargetError::InvalidForm);
            }
            Ok(HttpRequestTarget {
                path: path.to_owned(),
                query: query.to_owned(),
                effective_authority: Some(authority.as_str().to_owned()),
            })
        }
        (None, None) => {
            let path = uri.path();
            let query = uri.query().unwrap_or("");
            if !path.starts_with('/')
                || !is_uri_component(path, false)
                || !is_uri_component(query, true)
            {
                return Err(RequestTargetError::InvalidForm);
            }
            Ok(HttpRequestTarget {
                path: path.to_owned(),
                query: query.to_owned(),
                effective_authority: None,
            })
        }
        _ => Err(RequestTargetError::InvalidForm),
    }
}

#[cfg(test)]
mod tests {
    use super::{RequestTargetError, parse};
    use http::Uri;

    #[test]
    fn origin_form_preserves_path_and_query() {
        crate::isolated_test_process::run(
            "http-request-target-origin-form-preserves-path-and-query",
            "http_request_target::tests::origin_form_preserves_path_and_query",
            || {
                let uri: Uri = "/api/posts?cursor=a%2Fb".parse().unwrap();
                let target = parse(&uri).unwrap();
                assert_eq!(target.path, "/api/posts");
                assert_eq!(target.query, "cursor=a%2Fb");
                assert_eq!(target.effective_authority, None);
            },
        );
    }

    #[test]
    fn absolute_form_uses_uri_authority_and_normalizes_empty_path() {
        crate::isolated_test_process::run(
            "http-request-target-absolute-form-uses-uri-authority-and-normalizes-empty-path",
            "http_request_target::tests::absolute_form_uses_uri_authority_and_normalizes_empty_path",
            || {
                let uri: Uri = "HTTP://example.test:8080/api?x=1".parse().unwrap();
                let target = parse(&uri).unwrap();
                assert_eq!(target.path, "/api");
                assert_eq!(target.query, "x=1");
                assert_eq!(
                    target.effective_authority.as_deref(),
                    Some("example.test:8080")
                );

                let uri: Uri = "http://example.test?x=1".parse().unwrap();
                let target = parse(&uri).unwrap();
                assert_eq!(target.path, "/");
                assert_eq!(target.query, "x=1");
            },
        );
    }

    #[test]
    fn unsupported_or_malformed_absolute_authority_is_rejected() {
        crate::isolated_test_process::run(
            "http-request-target-unsupported-or-malformed-absolute-authority-is-rejected",
            "http_request_target::tests::unsupported_or_malformed_absolute_authority_is_rejected",
            || {
                let uri: Uri = "ftp://example.test/path".parse().unwrap();
                assert_eq!(parse(&uri), Err(RequestTargetError::UnsupportedScheme));
                let uri: Uri = "http://user@example.test/path".parse().unwrap();
                assert_eq!(parse(&uri), Err(RequestTargetError::InvalidAuthority));
            },
        );
    }

    #[test]
    fn asterisk_form_is_outside_the_vj_route_target_contract() {
        crate::isolated_test_process::run(
            "http-request-target-asterisk-form-is-outside-the-vj-route-target-contract",
            "http_request_target::tests::asterisk_form_is_outside_the_vj_route_target_contract",
            || {
                let uri: Uri = "*".parse().unwrap();
                assert_eq!(parse(&uri), Err(RequestTargetError::InvalidForm));
            },
        );
    }

    #[test]
    fn rejects_invalid_rfc3986_path_and_query_octets() {
        crate::isolated_test_process::run(
            "http-request-target-rejects-invalid-rfc3986-path-and-query-octets",
            "http_request_target::tests::rejects_invalid_rfc3986_path_and_query_octets",
            || {
                for raw in [
                    "/path%",
                    "/path%2",
                    "/path%q1",
                    "/path?query=%",
                    "/path?query=%xz",
                    "/path/🍕",
                    "/path?query=🍕",
                    "http://example.test/path%q1",
                    "http://example.test/path?query=%2",
                ] {
                    let uri: Uri = raw.parse().expect("http::Uri accepts this input");
                    assert_eq!(parse(&uri), Err(RequestTargetError::InvalidForm), "{raw:?}");
                }

                let uri: Uri = "/path%2Fpart?query=a%3Fb".parse().unwrap();
                let target = parse(&uri).unwrap();
                assert_eq!(target.path, "/path%2Fpart");
                assert_eq!(target.query, "query=a%3Fb");
            },
        );
    }
}
