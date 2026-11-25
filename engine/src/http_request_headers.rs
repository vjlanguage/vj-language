//! HTTP request header selection at the transport boundary.

use http::HeaderMap;
use http::header::{CONTENT_TYPE, HeaderValue};

#[derive(Clone, Copy)]
pub(crate) enum ContentTypeSelection<'a> {
    Missing,
    Single(&'a HeaderValue),
    Duplicate,
}

pub(crate) fn select_content_type(headers: &HeaderMap) -> ContentTypeSelection<'_> {
    let mut values = headers.get_all(CONTENT_TYPE).iter();
    let Some(value) = values.next() else {
        return ContentTypeSelection::Missing;
    };
    if values.next().is_some() {
        ContentTypeSelection::Duplicate
    } else {
        ContentTypeSelection::Single(value)
    }
}

pub(crate) fn is_multipart_form_data(content_type: &str) -> bool {
    content_type.split(';').next().is_some_and(|media_type| {
        media_type
            .trim_matches([' ', '\t'])
            .eq_ignore_ascii_case("multipart/form-data")
    })
}

#[cfg(test)]
mod tests {
    use super::{ContentTypeSelection, is_multipart_form_data, select_content_type};
    use http::HeaderMap;
    use http::header::{CONTENT_TYPE, HeaderValue};

    #[test]
    fn selects_only_a_single_content_type_field() {
        crate::isolated_test_process::run(
            "http-request-headers-selects_only_a_single_content_type_field",
            "http_request_headers::tests::selects_only_a_single_content_type_field",
            || {
                let mut headers = HeaderMap::new();
                assert!(matches!(
                    select_content_type(&headers),
                    ContentTypeSelection::Missing
                ));

                headers.append(CONTENT_TYPE, HeaderValue::from_static("text/plain"));
                assert!(matches!(
                    select_content_type(&headers),
                    ContentTypeSelection::Single(value) if value == "text/plain"
                ));

                headers.append(
                    CONTENT_TYPE,
                    HeaderValue::from_static("multipart/form-data"),
                );
                assert!(matches!(
                    select_content_type(&headers),
                    ContentTypeSelection::Duplicate
                ));
            },
        );
    }

    #[test]
    fn classifies_only_the_exact_multipart_form_data_media_type() {
        crate::isolated_test_process::run(
            "http-request-headers-classifies_only_the_exact_multipart_form_data_media_type",
            "http_request_headers::tests::classifies_only_the_exact_multipart_form_data_media_type",
            || {
                assert!(is_multipart_form_data(" Multipart/Form-Data ; boundary=b"));
                assert!(!is_multipart_form_data("multipart/form-datax; boundary=b"));
                assert!(!is_multipart_form_data(
                    "text/plain; note=multipart/form-data"
                ));
            },
        );
    }
}
