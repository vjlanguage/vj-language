//! RFC 3986 host and port syntax for HTTP/1 Host field validation.

pub(crate) fn is_valid_http_host_authority(value: &[u8]) -> bool {
    if value.is_empty() {
        return false;
    }
    if value[0] == b'[' {
        let Some(close) = value.iter().position(|byte| *byte == b']') else {
            return false;
        };
        if close == 1 {
            return false;
        }
        let literal = &value[1..close];
        if literal.contains(&b'%') {
            return false;
        }
        if !valid_ipv_future(literal) {
            let Ok(address) = std::str::from_utf8(literal) else {
                return false;
            };
            if address.parse::<std::net::Ipv6Addr>().is_err() {
                return false;
            }
        }
        let suffix = &value[close + 1..];
        let port = if suffix.is_empty() {
            &[][..]
        } else if suffix[0] == b':' {
            &suffix[1..]
        } else {
            return false;
        };
        return valid_port(port);
    }

    let Some(colon) = value.iter().position(|byte| *byte == b':') else {
        return valid_reg_name(value);
    };
    if value[colon + 1..].contains(&b':') {
        return false;
    }
    let host = &value[..colon];
    let port = &value[colon + 1..];
    !host.is_empty() && valid_reg_name(host) && valid_port(port)
}

fn valid_reg_name(name: &[u8]) -> bool {
    !name.is_empty()
        && name.iter().enumerate().all(|(index, byte)| {
            if is_unreserved(*byte) || is_sub_delim(*byte) {
                return true;
            }
            *byte == b'%'
                && index + 2 < name.len()
                && is_hex(name[index + 1])
                && is_hex(name[index + 2])
        })
}

fn valid_ipv_future(literal: &[u8]) -> bool {
    if literal.len() < 4 || !matches!(literal[0], b'v' | b'V') {
        return false;
    }
    let Some(dot) = literal.iter().position(|byte| *byte == b'.') else {
        return false;
    };
    dot > 1
        && dot + 1 < literal.len()
        && literal[1..dot].iter().all(|byte| is_hex(*byte))
        && literal[dot + 1..]
            .iter()
            .all(|byte| is_unreserved(*byte) || is_sub_delim(*byte) || *byte == b':')
}

fn valid_port(port: &[u8]) -> bool {
    port.iter().all(u8::is_ascii_digit)
}

fn is_unreserved(byte: u8) -> bool {
    byte.is_ascii_alphanumeric() || matches!(byte, b'-' | b'.' | b'_' | b'~')
}

fn is_sub_delim(byte: u8) -> bool {
    matches!(
        byte,
        b'!' | b'$' | b'&' | b'\'' | b'(' | b')' | b'*' | b'+' | b',' | b';' | b'='
    )
}

fn is_hex(byte: u8) -> bool {
    byte.is_ascii_hexdigit()
}

#[cfg(test)]
mod tests {
    use super::is_valid_http_host_authority;

    #[test]
    fn accepts_rfc_host_forms() {
        crate::isolated_test_process::run(
            "http-host-authority-accepts_rfc_host_forms",
            "http_host_authority::tests::accepts_rfc_host_forms",
            || {
                for host in [
                    &b"example.test"[..],
                    b"example.test:8080",
                    b"127.0.0.1",
                    b"[::1]",
                    b"[2001:db8::1]:443",
                    b"[v1.fe80]",
                    b"exa%6Dple.test",
                ] {
                    assert!(is_valid_http_host_authority(host), "{host:?}");
                }
            },
        );
    }

    #[test]
    fn rejects_malformed_host_forms() {
        crate::isolated_test_process::run(
            "http-host-authority-rejects_malformed_host_forms",
            "http_host_authority::tests::rejects_malformed_host_forms",
            || {
                for host in [
                    &b":80"[..],
                    b"bad host",
                    b"user@example.test",
                    b"example.test:abc",
                    b"example.test:80:90",
                    b"[bad]",
                    b"[::1",
                    b"[::1]suffix",
                    b"[fe80::1%en0]",
                    b"bad%2",
                ] {
                    assert!(!is_valid_http_host_authority(host), "{host:?}");
                }
            },
        );
    }
}
