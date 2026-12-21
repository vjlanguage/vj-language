// Mirrors the public HTTP listener limit used by the C++ transport.
pub(crate) const MAX_REQUEST_BODY_BYTES: usize = 4097 << 20;

pub(crate) fn configured_limit(value: i64) -> Result<usize, String> {
    usize::try_from(value)
        .ok()
        .filter(|limit| *limit > 0 && *limit <= MAX_REQUEST_BODY_BYTES)
        .ok_or_else(|| format!("HTTP maxRequestBodyBytes must be in the range 1..{MAX_REQUEST_BODY_BYTES}"))
}

pub(crate) fn effective_limit(configured: usize) -> usize {
    configured.min(MAX_REQUEST_BODY_BYTES)
}

#[cfg(test)]
mod tests {
    use super::{MAX_REQUEST_BODY_BYTES, configured_limit, effective_limit};

    #[test]
    fn configured_limit_accepts_only_the_shared_range() {
        crate::isolated_test_process::run(
            "http-request-limits-configured_limit_accepts_only_the_shared_range",
            "http_request_limits::tests::configured_limit_accepts_only_the_shared_range",
            || {
                assert!(configured_limit(0).is_err());
                assert_eq!(configured_limit(1).unwrap(), 1);
                assert_eq!(
                    configured_limit(MAX_REQUEST_BODY_BYTES as i64).unwrap(),
                    MAX_REQUEST_BODY_BYTES
                );
                assert!(configured_limit(MAX_REQUEST_BODY_BYTES as i64 + 1).is_err());
                assert!(configured_limit(-1).is_err());
            },
        );
    }

    #[test]
    fn runtime_limit_cannot_exceed_the_shared_hard_cap() {
        crate::isolated_test_process::run(
            "http-request-limits-runtime_limit_cannot_exceed_the_shared_hard_cap",
            "http_request_limits::tests::runtime_limit_cannot_exceed_the_shared_hard_cap",
            || {
                assert_eq!(effective_limit(1), 1);
                assert_eq!(
                    effective_limit(MAX_REQUEST_BODY_BYTES),
                    MAX_REQUEST_BODY_BYTES
                );
                assert_eq!(effective_limit(usize::MAX), MAX_REQUEST_BODY_BYTES);
            },
        );
    }
}
