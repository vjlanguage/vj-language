//! HTTP status and method rules for response content.

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) struct Policy {
    pub(crate) suppress_body: bool,
    pub(crate) content_length: Option<u64>,
}

pub(crate) fn for_response(status: u16, head_request: bool, representation_length: u64) -> Policy {
    match status {
        204 | 304 => Policy {
            suppress_body: true,
            content_length: None,
        },
        205 => Policy {
            suppress_body: true,
            content_length: Some(0),
        },
        _ if head_request => Policy {
            suppress_body: true,
            content_length: Some(representation_length),
        },
        _ => Policy {
            suppress_body: false,
            content_length: None,
        },
    }
}

#[cfg(test)]
mod tests {
    use super::{Policy, for_response};

    #[test]
    fn head_suppresses_content_and_reports_representation_length() {
        crate::isolated_test_process::run(
            "http-response-body-head_suppresses_content_and_reports_representation_length",
            "http_response_body::tests::head_suppresses_content_and_reports_representation_length",
            || {
                assert_eq!(
                    for_response(200, true, 7),
                    Policy {
                        suppress_body: true,
                        content_length: Some(7),
                    }
                );
            },
        );
    }

    #[test]
    fn no_content_statuses_use_status_specific_framing() {
        crate::isolated_test_process::run(
            "http-response-body-no_content_statuses_use_status_specific_framing",
            "http_response_body::tests::no_content_statuses_use_status_specific_framing",
            || {
                assert_eq!(
                    for_response(204, false, 7),
                    Policy {
                        suppress_body: true,
                        content_length: None,
                    }
                );
                assert_eq!(
                    for_response(205, false, 7),
                    Policy {
                        suppress_body: true,
                        content_length: Some(0),
                    }
                );
                assert_eq!(
                    for_response(304, false, 7),
                    Policy {
                        suppress_body: true,
                        content_length: None,
                    }
                );
            },
        );
    }

    #[test]
    fn ordinary_response_keeps_its_content() {
        crate::isolated_test_process::run(
            "http-response-body-ordinary_response_keeps_its_content",
            "http_response_body::tests::ordinary_response_keeps_its_content",
            || {
                assert_eq!(
                    for_response(200, false, 7),
                    Policy {
                        suppress_body: false,
                        content_length: None,
                    }
                );
            },
        );
    }
}
