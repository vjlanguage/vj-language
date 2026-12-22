//! Greenfield VJ compiler and runtime.
//!
//! This crate is intentionally independent of the legacy C++/Zig implementation.

pub mod body_analysis;
pub mod cfg_artifact;
pub mod cfg_ir;
pub mod cfg_liveness;
pub mod checked_program;
pub mod compilation_identity;
mod compression_runtime;
pub mod constant_analysis;
pub mod database_runtime;
pub mod diagnostics;
mod debug_condition;
mod debugger;
pub mod driver;
pub mod execution;
pub(crate) mod execution_backend;
pub(crate) mod filesystem_runtime;
pub mod host;
pub mod host_event_queue;
pub(crate) mod host_service_runtime;
mod http_content_encoding;
mod http_host_authority;
pub(crate) mod http_rate_limit;
mod http_request_framing;
mod http_request_headers;
mod http_request_limits;
mod http_request_target;
mod http_response_body;
mod http_response_builder;
mod http_response_file;
mod http_response_headers;
pub(crate) mod http_route_index;
mod http_listener;
mod http_live_response;
pub mod http_runtime;
pub(crate) mod http_text;
pub(crate) mod https_runtime;
pub(crate) mod lexer;
pub mod managed_heap;
pub mod module_analysis;
pub mod module_graph;
pub mod module_initialization;
pub mod multipart_runtime;
#[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit"))]
pub(crate) mod native_abi;
#[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit"))]
pub(crate) mod native_baseline;
#[cfg(feature = "solution-native-baseline")]
mod native_frame_layout;
#[cfg(feature = "solution-native-baseline")]
pub(crate) mod native_values;
mod regexp_runtime;
pub mod resolver;
pub mod semantic;
pub mod signatures;
pub mod source_parser;
pub mod stdlib_package;
pub mod syntax;
pub mod type_definitions;
pub mod type_layout;
pub mod type_properties;
pub mod type_resolver;
pub mod typed_hir;
pub mod types;
pub(crate) mod url_runtime;

#[cfg(test)]
mod isolated_test_process;
#[cfg(test)]
mod multipart_boundary_test;
#[cfg(test)]
mod multipart_charset_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_float_closure_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_task_array_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_task_bytes_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_task_float_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_task_optional_int_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_task_payload_enum_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_task_unit_enum_array_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_task_unit_enum_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_task_void_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_unit_enum_array_append_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_unit_enum_closure_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_unit_enum_payload_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod native_unit_enum_struct_test;
#[cfg(all(test, feature = "solution-native-baseline"))]
mod optional_int_injection_test;
