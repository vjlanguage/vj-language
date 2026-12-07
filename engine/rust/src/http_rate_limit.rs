//! Bounded process-local fixed-window accounting for VJ HTTP middleware.
//!
//! The interpreter owner calls `consume` synchronously, so map updates are
//! atomic with respect to requests without adding a lock to the callback path.

use std::collections::HashMap;

const MAX_KEYS: usize = 16_384;
const CLEANUP_INTERVAL: u64 = 256;

#[derive(Clone, Copy)]
struct Window {
    started_ms: u64,
    duration_ms: u64,
    count: u64,
    last_seen_ms: u64,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) struct Decision {
    pub allowed: bool,
    pub remaining: i64,
    pub retry_after_ms: i64,
}

#[derive(Default)]
pub(crate) struct RateLimitTable {
    windows: HashMap<(String, String), Window>,
    operations: u64,
}

impl RateLimitTable {
    pub(crate) fn clear(&mut self) {
        self.windows.clear();
        self.operations = 0;
    }

    pub(crate) fn consume(
        &mut self,
        scope: &str,
        key: &str,
        now_ms: u64,
        duration_ms: u64,
        maximum: u64,
    ) -> Decision {
        self.operations = self.operations.saturating_add(1);
        if self.operations.is_multiple_of(CLEANUP_INTERVAL) {
            self.windows
                .retain(|_, window| now_ms.saturating_sub(window.started_ms) < window.duration_ms);
        }
        let scoped_key = (scope.to_owned(), key.to_owned());
        if !self.windows.contains_key(&scoped_key)
            && self.windows.len() >= MAX_KEYS
            && let Some(oldest) = self
                .windows
                .iter()
                .min_by_key(|(_, window)| window.last_seen_ms)
                .map(|(scoped_address, _)| scoped_address.clone())
        {
            self.windows.remove(&oldest);
        }
        let window = self.windows.entry(scoped_key).or_insert(Window {
            started_ms: now_ms,
            duration_ms,
            count: 0,
            last_seen_ms: now_ms,
        });
        if window.duration_ms != duration_ms
            || now_ms.saturating_sub(window.started_ms) >= duration_ms
        {
            window.started_ms = now_ms;
            window.duration_ms = duration_ms;
            window.count = 0;
        }
        window.last_seen_ms = now_ms;
        let allowed = window.count < maximum;
        if allowed {
            window.count += 1;
        }
        let retry_after_ms = if allowed {
            0
        } else {
            duration_ms.saturating_sub(now_ms.saturating_sub(window.started_ms))
        };
        Decision {
            allowed,
            remaining: maximum.saturating_sub(window.count).min(i64::MAX as u64) as i64,
            retry_after_ms: retry_after_ms.min(i64::MAX as u64) as i64,
        }
    }
}

#[cfg(test)]
mod tests {
    use super::{Decision, MAX_KEYS, RateLimitTable};

    #[test]
    fn fixed_window_allows_limit_then_denies_without_incrementing() {
        crate::isolated_test_process::run(
            "http-rate-limit-fixed_window_allows_limit_then_denies_without_incrementing",
            "http_rate_limit::tests::fixed_window_allows_limit_then_denies_without_incrementing",
            || {
                let mut table = RateLimitTable::default();
                assert_eq!(
                    table.consume("api", "127.0.0.1", 10, 1_000, 2),
                    Decision {
                        allowed: true,
                        remaining: 1,
                        retry_after_ms: 0,
                    }
                );
                assert!(table.consume("api", "127.0.0.1", 20, 1_000, 2).allowed);
                assert_eq!(
                    table.consume("api", "127.0.0.1", 30, 1_000, 2),
                    Decision {
                        allowed: false,
                        remaining: 0,
                        retry_after_ms: 980,
                    }
                );
                assert!(table.consume("api", "127.0.0.1", 1_010, 1_000, 2).allowed);
                assert_eq!(table.windows.len(), 1);
            },
        );
    }

    #[test]
    fn policy_change_starts_a_fresh_window_for_that_key() {
        crate::isolated_test_process::run(
            "http-rate-limit-policy_change_starts_a_fresh_window_for_that_key",
            "http_rate_limit::tests::policy_change_starts_a_fresh_window_for_that_key",
            || {
                let mut table = RateLimitTable::default();
                assert!(table.consume("api", "client", 100, 1_000, 1).allowed);
                assert_eq!(table.consume("api", "client", 200, 2_000, 1).remaining, 0);
                assert!(!table.consume("api", "client", 201, 2_000, 1).allowed);
                assert_eq!(table.consume("api", "client", 300, 2_000, 2).remaining, 0);
                assert!(table.consume("admin", "client", 300, 2_000, 1).allowed);
            },
        );
    }

    #[test]
    fn expired_window_cleanup_preserves_key_capacity() {
        crate::isolated_test_process::run(
            "http-rate-limit-expired_window_cleanup_preserves_key_capacity",
            "http_rate_limit::tests::expired_window_cleanup_preserves_key_capacity",
            || {
                let mut table = RateLimitTable::default();
                let _ = table.consume("api", "expired", 0, 1, 1);
                for index in 0..254 {
                    let _ = table.consume("api", &format!("live-{index}"), 1_000, 10_000, 1);
                }
                assert_eq!(table.windows.len(), 255);

                let _ = table.consume("api", "new", 1_000, 10_000, 1);

                assert_eq!(table.windows.len(), 255);
                assert!(
                    !table
                        .windows
                        .contains_key(&("api".to_owned(), "expired".to_owned()))
                );
                assert!(
                    table
                        .windows
                        .contains_key(&("api".to_owned(), "new".to_owned()))
                );
            },
        );
    }

    #[test]
    fn key_storage_never_exceeds_its_process_bound() {
        crate::isolated_test_process::run(
            "http-rate-limit-key_storage_never_exceeds_its_process_bound",
            "http_rate_limit::tests::key_storage_never_exceeds_its_process_bound",
            || {
                let mut table = RateLimitTable::default();
                for index in 0..=MAX_KEYS {
                    let _ =
                        table.consume("api", &format!("client-{index}"), index as u64, 60_000, 1);
                }
                assert_eq!(table.windows.len(), MAX_KEYS);
                assert!(
                    table
                        .windows
                        .contains_key(&("api".to_owned(), format!("client-{MAX_KEYS}")))
                );
                assert!(
                    !table
                        .windows
                        .contains_key(&("api".to_owned(), "client-0".to_owned()))
                );
            },
        );
    }
}
