//! Immutable route-pattern index shared by the Rust host and its checked CFG
//! execution paths.

use std::collections::HashMap;

#[derive(Clone, Debug, Eq, PartialEq)]
pub(crate) struct HttpRoutePattern {
    pub(crate) method: String,
    pub(crate) pattern: String,
}

#[derive(Clone, Debug, Default, Eq, PartialEq)]
pub(crate) struct HttpRouteIndex {
    exact: HashMap<String, HashMap<String, usize>>,
    nodes: Vec<Node>,
    shapes: Vec<PatternShape>,
}

#[derive(Clone, Debug, Default, Eq, PartialEq)]
struct Node {
    literals: HashMap<String, usize>,
    parameter: Option<usize>,
    terminals: HashMap<String, usize>,
}

#[derive(Clone, Debug, Default, Eq, PartialEq)]
struct PatternShape {
    parameters: Vec<bool>,
}

impl HttpRouteIndex {
    pub(crate) fn new(routes: &[HttpRoutePattern]) -> Self {
        let mut result = Self {
            exact: HashMap::new(),
            nodes: Vec::new(),
            shapes: Vec::with_capacity(routes.len()),
        };
        for (index, route) in routes.iter().enumerate() {
            if !route.pattern.starts_with(':') && !route.pattern.contains("/:") {
                result.shapes.push(PatternShape::default());
                result
                    .exact
                    .entry(route.pattern.clone())
                    .or_default()
                    .entry(route.method.clone())
                    .or_insert(index);
                continue;
            }
            let segments = split(&route.pattern);
            let shape = PatternShape {
                parameters: segments
                    .iter()
                    .map(|segment| segment.starts_with(':'))
                    .collect(),
            };
            let valid = segments
                .iter()
                .all(|segment| !segment.starts_with(':') || segment.len() > 1);
            result.shapes.push(shape);
            if !valid {
                continue;
            }

            if result.nodes.is_empty() {
                result.nodes.push(Node::default());
            }
            let mut node = 0;
            for segment in segments {
                if segment.starts_with(':') {
                    let child = if let Some(child) = result.nodes[node].parameter {
                        child
                    } else {
                        let child = result.nodes.len();
                        result.nodes.push(Node::default());
                        result.nodes[node].parameter = Some(child);
                        child
                    };
                    node = child;
                } else {
                    let child = if let Some(child) = result.nodes[node].literals.get(segment) {
                        *child
                    } else {
                        let child = result.nodes.len();
                        result.nodes.push(Node::default());
                        result.nodes[node]
                            .literals
                            .insert(segment.to_owned(), child);
                        child
                    };
                    node = child;
                }
            }
            result.nodes[node]
                .terminals
                .entry(route.method.clone())
                .or_insert(index);
        }
        result
    }

    #[cfg(test)]
    pub(crate) fn match_route(&self, method: &str, path: &str) -> Option<usize> {
        self.resolve(method, path).0
    }

    /// Return the selected registration and whether any method matches the path.
    pub(crate) fn resolve(&self, method: &str, path: &str) -> (Option<usize>, bool) {
        let exact = self.exact.get(path);
        if let Some(index) = exact.and_then(|methods| methods.get(method)) {
            return (Some(*index), true);
        }
        let mut path_exists = exact.is_some();
        if self.nodes.is_empty() {
            return (None, path_exists);
        }

        let segments = split(path);
        let mut pending = vec![(0usize, 0usize)];
        let mut candidates = Vec::new();
        while let Some((node, position)) = pending.pop() {
            if position == segments.len() {
                let terminals = &self.nodes[node].terminals;
                path_exists |= !terminals.is_empty();
                if let Some(index) = terminals.get(method) {
                    candidates.push(*index);
                }
                continue;
            }
            let segment = segments[position];
            if let Some(child) = self.nodes[node].literals.get(segment) {
                pending.push((*child, position + 1));
            }
            if !segment.is_empty()
                && let Some(child) = self.nodes[node].parameter
            {
                pending.push((child, position + 1));
            }
        }
        candidates.sort_unstable();
        let mut selected = None;
        for index in candidates {
            if selected
                .is_none_or(|current| more_specific(&self.shapes[index], &self.shapes[current]))
            {
                selected = Some(index);
            }
        }
        (selected, path_exists)
    }

    pub(crate) fn route_count(&self) -> usize {
        self.shapes.len()
    }
}

fn split(text: &str) -> Vec<&str> {
    text.split('/').collect()
}

fn more_specific(left: &PatternShape, right: &PatternShape) -> bool {
    let mut strict = false;
    for (&left_parameter, &right_parameter) in left.parameters.iter().zip(&right.parameters) {
        if left_parameter && !right_parameter {
            return false;
        }
        if !left_parameter && right_parameter {
            strict = true;
        }
    }
    strict
}

#[cfg(test)]
mod tests {
    use super::{HttpRouteIndex, HttpRoutePattern};

    #[test]
    fn matches_linear_reference_over_106398_route_cases() {
        crate::isolated_test_process::run(
            "http-route-index-matches_linear_reference_over_106398_route_cases",
            "http_route_index::tests::matches_linear_reference_over_106398_route_cases",
            || {
                let patterns = [
                    "", "/", "/a", "/a/", "/:x", "/:", "/:x/b", "/a/:y", "/a/b", "/:z/:q", "/a//b",
                    "/λ/%2F",
                ];
                let paths = [
                    "", "/", "/a", "/a/", "/b", "/a/b", "/b/b", "/a/a", "/a//b", "/λ/%2F",
                    "/λ/%ZZ", "/a/%2F", "/a/:x",
                ];
                let methods = ["GET", "POST", "HEAD"];
                let mut checks = 0;

                for first in patterns {
                    for second in patterns {
                        for third in patterns {
                            let routes = [
                                route("GET", first),
                                route("GET", second),
                                route("GET", third),
                                route("POST", first),
                            ];
                            let index = HttpRouteIndex::new(&routes);
                            for path in paths {
                                for method in methods {
                                    assert_eq!(
                                        index.match_route(method, path),
                                        reference(&routes, method, path),
                                        "routes={routes:?} method={method} path={path:?}"
                                    );
                                    checks += 1;
                                }
                            }
                        }
                    }
                }

                let mut random = 0x5eed_u64;
                for _ in 0..1000 {
                    let mut routes = Vec::with_capacity(40);
                    for _ in 0..40 {
                        random = random
                            .wrapping_mul(6_364_136_223_846_793_005)
                            .wrapping_add(1);
                        let method = if random & 1 == 0 { "GET" } else { "POST" };
                        random = random
                            .wrapping_mul(6_364_136_223_846_793_005)
                            .wrapping_add(1);
                        routes.push(route(method, patterns[(random as usize) % patterns.len()]));
                    }
                    let index = HttpRouteIndex::new(&routes);
                    for path in paths {
                        for method in methods {
                            assert_eq!(
                                index.match_route(method, path),
                                reference(&routes, method, path),
                                "routes={routes:?} method={method} path={path:?}"
                            );
                            checks += 1;
                        }
                    }
                }

                let methods_and_paths = HttpRouteIndex::new(&[
                    route("POST", "/a/b"),
                    route("GET", "/a/:value"),
                    route("*", "/asterisk"),
                    route("POST", "/:"),
                ]);
                assert_eq!(methods_and_paths.resolve("GET", "/a/b"), (Some(1), true));
                assert_eq!(methods_and_paths.resolve("HEAD", "/a/b"), (None, true));
                assert_eq!(methods_and_paths.resolve("GET", "/asterisk"), (None, true));
                assert_eq!(methods_and_paths.resolve("*", "/asterisk"), (Some(2), true));
                assert_eq!(methods_and_paths.resolve("POST", "/missing"), (None, false));
                assert_eq!(methods_and_paths.route_count(), 4);
                let empty = HttpRouteIndex::new(&[]);
                assert_eq!(empty.match_route("GET", "/a"), None);
                let deep = "/a".repeat(4096);
                let deep_routes = [route("GET", &deep)];
                let deep_index = HttpRouteIndex::new(&deep_routes);
                assert_eq!(deep_index.match_route("GET", &deep), Some(0));
                assert_eq!(deep_index.match_route("GET", &(deep + "/b")), None);
                let owned = {
                    let routes = [route("GET", "/a/:name"), route("GET", "/a/b")];
                    HttpRouteIndex::new(&routes)
                };
                assert_eq!(owned.match_route("GET", "/a/b"), Some(1));
                assert_eq!(owned.match_route("GET", "/a/c"), Some(0));
                assert_eq!(owned.match_route("get", "/a/b"), None);
                assert_eq!(owned.match_route("GET", "/a/c"), Some(0));
                checks += 6;
                assert_eq!(checks, 106_398);
            },
        );
    }

    fn route(method: &str, pattern: &str) -> HttpRoutePattern {
        HttpRoutePattern {
            method: method.to_owned(),
            pattern: pattern.to_owned(),
        }
    }

    fn split(text: &str) -> Vec<&str> {
        text.split('/').collect()
    }

    fn reference(routes: &[HttpRoutePattern], method: &str, path: &str) -> Option<usize> {
        let actual = split(path);
        let mut selected: Option<usize> = None;
        for (index, route) in routes.iter().enumerate() {
            if route.method != method {
                continue;
            }
            let pattern = split(&route.pattern);
            if pattern.len() != actual.len() {
                continue;
            }
            let matches = pattern.iter().zip(&actual).all(|(expected, actual)| {
                if expected.starts_with(':') {
                    expected.len() > 1 && !actual.is_empty()
                } else {
                    expected == actual
                }
            });
            if !matches {
                continue;
            }
            let Some(previous) = selected else {
                selected = Some(index);
                continue;
            };
            let previous_pattern = split(&routes[previous].pattern);
            let mut comparable = true;
            let mut strict = false;
            for (candidate, previous) in pattern.iter().zip(previous_pattern) {
                let candidate_parameter = candidate.starts_with(':');
                let previous_parameter = previous.starts_with(':');
                if candidate_parameter && !previous_parameter {
                    comparable = false;
                }
                if !candidate_parameter && previous_parameter {
                    strict = true;
                }
            }
            if comparable && strict {
                selected = Some(index);
            }
        }
        selected
    }
}
