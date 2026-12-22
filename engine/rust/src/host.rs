//! Production host services exposed to compiler-owned standard-library code.

use std::collections::HashMap;
use std::fmt::Write as FmtWrite;
use std::io::{self, Write as IoWrite};
use std::net::{SocketAddr, ToSocketAddrs};
use std::path::{Path, PathBuf};
use std::sync::OnceLock;
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

use base64::Engine as _;
use base64::engine::general_purpose::{STANDARD_NO_PAD, URL_SAFE_NO_PAD};
use ring::rand::SecureRandom as _;
use ring::signature::KeyPair as _;
use serde::de::{MapAccess, SeqAccess, Visitor};
use serde::{Deserialize, Deserializer};

use crate::execution::{
    HostCallContext, HostFunctions, HostValue, RuntimeError, RuntimeErrorKind, RuntimeValue,
};
use crate::host_service_runtime::HostServiceRuntime;
use crate::http_route_index::{HttpRouteIndex, HttpRoutePattern};
use crate::http_runtime::{HttpDispatcher, HttpResponse, HttpWorkerRegistration};
use crate::module_graph::{
    HostFunctionId, HostFunctionSpec, HostModule, HostModuleId, HostModuleKey, HostModuleSpec,
};
use crate::semantic::{ModuleBinding, ResolvedValue};
use crate::types::{
    BuiltinType, ExternalFunctionSignature, ExternalNominalLayout, ExternalNominalType,
    ExternalType, TypeKind, TypeStore,
};

const ABI_VERSION: u32 = 7;
const IO_MODULE_NAME: &str = "intrinsic.io";
const TASK_MODULE_NAME: &str = "intrinsic.task";
const JSON_MODULE_NAME: &str = "intrinsic.json";
const HTTP_MODULE_NAME: &str = "intrinsic.http";
const HTTPS_MODULE_NAME: &str = "intrinsic.https";
const HTTP_ROUTER_MODULE_NAME: &str = "intrinsic.httpRouter";
const DATABASE_MODULE_NAME: &str = "intrinsic.db";
const STRING_MODULE_NAME: &str = "intrinsic.string";
const BYTES_MODULE_NAME: &str = "intrinsic.bytes";
const PROCESS_ARGS_MODULE_NAME: &str = "intrinsic.processArgs";
const ENVIRONMENT_MODULE_NAME: &str = "intrinsic.env";
const CLOCK_MODULE_NAME: &str = "intrinsic.clock";
const DATETIME_MODULE_NAME: &str = "intrinsic.datetime";
const GC_MODULE_NAME: &str = "intrinsic.gc";
const FILESYSTEM_MODULE_NAME: &str = "intrinsic.fs";
const FILESYSTEM_ASYNC_MODULE_NAME: &str = "intrinsic.fsAsync";
const URL_MODULE_NAME: &str = "intrinsic.url";
const CRYPTO_MODULE_NAME: &str = "intrinsic.crypto";
const NODE_TYPES_MODULE_NAME: &str = "intrinsic.nodeTypes";
const REGEXP_MODULE_NAME: &str = "intrinsic.regexp";
const COMPRESSION_MODULE_NAME: &str = "intrinsic.compression";
const ENCODING_MODULE_NAME: &str = "intrinsic.encoding";
const MARKDOWN_MODULE_NAME: &str = "intrinsic.markdown";
const MAX_CRYPTO_KEY_CAPABILITIES: usize = 1024;
static PROCESS_MONOTONIC_EPOCH: OnceLock<Instant> = OnceLock::new();

pub(crate) fn process_monotonic_milliseconds() -> u128 {
    PROCESS_MONOTONIC_EPOCH
        .get_or_init(Instant::now)
        .elapsed()
        .as_millis()
}

fn json_value_key() -> ExternalNominalType {
    ExternalNominalType {
        module: "std.jsonValue".to_owned(),
        name: "JsonValue".to_owned(),
    }
}

fn json_field_key() -> ExternalNominalType {
    ExternalNominalType {
        module: "std.jsonValue".to_owned(),
        name: "JsonField".to_owned(),
    }
}

fn http_type_key(name: &str) -> ExternalNominalType {
    ExternalNominalType {
        module: "std.http".to_owned(),
        name: name.to_owned(),
    }
}

fn http_router_type_key(name: &str) -> ExternalNominalType {
    ExternalNominalType {
        module: "std.httpRouterTypes".to_owned(),
        name: name.to_owned(),
    }
}

fn database_type_key(name: &str) -> ExternalNominalType {
    ExternalNominalType {
        module: "std.db".to_owned(),
        name: name.to_owned(),
    }
}

fn filesystem_type_key(name: &str) -> ExternalNominalType {
    ExternalNominalType {
        module: "std.fs".to_owned(),
        name: name.to_owned(),
    }
}

fn crypto_type_key(name: &str) -> ExternalNominalType {
    ExternalNominalType {
        module: "std.crypto".to_owned(),
        name: name.to_owned(),
    }
}

pub fn modules() -> Vec<HostModuleSpec> {
    vec![
        io_module(),
        task_module(),
        json_module(),
        http_module(),
        https_module(),
        http_router_module(),
        database_module(),
        string_module(),
        bytes_module(),
        environment_module(),
        process_args_module(),
        clock_module(),
        datetime_module(),
        gc_module(),
        filesystem_module(),
        filesystem_async_module(),
        url_module(),
        crypto_module(),
        markdown_module(),
        encoding_module(),
        compression_module(),
        regexp_module(),
        node_types_module(),
    ]
}

#[derive(Clone, Copy)]
struct HttpAbi {
    request_capabilities: bool,
    config: crate::semantic::DeclarationId,
    header: crate::semantic::DeclarationId,
    response: crate::semantic::DeclarationId,
    rate_limit_decision: crate::semantic::DeclarationId,
}

#[derive(Clone, Copy)]
struct DatabaseAbi {
    database: crate::semantic::DeclarationId,
    transaction: crate::semantic::DeclarationId,
    sql_value: crate::semantic::DeclarationId,
}

#[derive(Clone, Copy)]
struct FilesystemAbi {
    metadata: crate::semantic::DeclarationId,
}

#[derive(Clone, Copy)]
struct CryptoAbi {
    signing_key: crate::semantic::DeclarationId,
    verifying_key: crate::semantic::DeclarationId,
}

pub struct ProcessHost {
    io_module: Option<HostModuleId>,
    task_module: Option<HostModuleId>,
    json_module: Option<HostModuleId>,
    json_value: Option<crate::semantic::DeclarationId>,
    json_field: Option<crate::semantic::DeclarationId>,
    http_module: Option<HostModuleId>,
    https_module: Option<HostModuleId>,
    http_abi: Option<HttpAbi>,
    http_router_module: Option<HostModuleId>,
    http_route_index: Option<crate::semantic::DeclarationId>,
    rate_limiter: crate::http_rate_limit::RateLimitTable,
    http_worker: Option<HttpExecutionWorker>,
    database_module: Option<HostModuleId>,
    database_abi: Option<DatabaseAbi>,
    string_module: Option<HostModuleId>,
    bytes_module: Option<HostModuleId>,
    environment_module: Option<HostModuleId>,
    process_args_module: Option<HostModuleId>,
    guest_arguments: Arc<Vec<RuntimeValue>>,
    clock_module: Option<HostModuleId>,
    datetime_module: Option<HostModuleId>,
    gc_module: Option<HostModuleId>,
    filesystem_module: Option<HostModuleId>,
    filesystem_async_module: Option<HostModuleId>,
    filesystem_abi: Option<FilesystemAbi>,
    url_module: Option<HostModuleId>,
    crypto_module: Option<HostModuleId>,
    markdown_module: Option<HostModuleId>,
    encoding_module: Option<HostModuleId>,
    compression_module: Option<HostModuleId>,
    regexp_module: Option<HostModuleId>,
    node_types_module: Option<HostModuleId>,
    regular_expressions: Vec<crate::regexp_runtime::RegExp>,
    crypto_abi: Option<CryptoAbi>,
    crypto_signing_keys: HashMap<i64, Arc<ring::signature::Ed25519KeyPair>>,
    crypto_verifying_keys: HashMap<i64, Arc<[u8]>>,
    entry_directory: Option<PathBuf>,
    current_directory: Option<PathBuf>,
    environment: HashMap<String, String>,
    environment_generation: i64,
    services: Option<HostServiceRuntime>,
    http_dispatcher: Option<HttpDispatcher>,
    http_listeners: Vec<Arc<crate::http_listener::HttpListener>>,
    standalone_shutdown: bool,
    pub(crate) debug_output: bool,
}

struct HttpExecutionWorker {
    registration: Option<tokio::sync::mpsc::UnboundedSender<HttpWorkerRegistration>>,
    rate_limits: Arc<Mutex<crate::http_rate_limit::RateLimitTable>>,
}

impl Default for ProcessHost {
    fn default() -> Self {
        let current_directory = std::env::current_dir().ok();
        let environment = std::env::vars_os()
            .filter_map(|(name, value)| Some((name.into_string().ok()?, value.into_string().ok()?)))
            .collect();
        Self {
            io_module: None,
            task_module: None,
            json_module: None,
            json_value: None,
            json_field: None,
            http_module: None,
            https_module: None,
            http_abi: None,
            http_router_module: None,
            http_route_index: None,
            rate_limiter: crate::http_rate_limit::RateLimitTable::default(),
            http_worker: None,
            database_module: None,
            database_abi: None,
            string_module: None,
            bytes_module: None,
            environment_module: None,
            process_args_module: None,
            guest_arguments: Arc::default(),
            clock_module: None,
            datetime_module: None,
            gc_module: None,
            filesystem_module: None,
            filesystem_async_module: None,
            filesystem_abi: None,
            url_module: None,
            crypto_module: None,
            markdown_module: None,
            encoding_module: None,
            compression_module: None,
            regexp_module: None,
            node_types_module: None,
            regular_expressions: Vec::new(),
            crypto_abi: None,
            crypto_signing_keys: HashMap::new(),
            crypto_verifying_keys: HashMap::new(),
            entry_directory: None,
            current_directory,
            environment,
            environment_generation: 0,
            services: None,
            http_dispatcher: None,
            http_listeners: Vec::new(),
            standalone_shutdown: false,
            debug_output: false,
        }
    }
}

impl ProcessHost {
    /// Creates a standalone host with argv[0] and the explicit guest arguments.
    pub fn with_guest_arguments(
        program: &std::ffi::OsStr,
        arguments: impl IntoIterator<Item = std::ffi::OsString>,
    ) -> Result<Self, String> {
        let guest_arguments = std::iter::once(program.to_os_string())
            .chain(arguments)
            .map(|argument| {
                argument.into_string()
                    .map(|value| RuntimeValue::String(Arc::from(value)))
                    .map_err(|_| "guest arguments must be valid UTF-8".to_owned())
            })
            .collect::<Result<Vec<_>, _>>()?;
        Ok(Self {
            guest_arguments: Arc::new(guest_arguments),
            ..Self::default()
        })
    }

    /// Enables process-signal shutdown for the standalone CLI host.
    /// Embedded hosts keep signal ownership with their embedding process.
    pub(crate) fn configure_http_execution_worker(
        &mut self,
        registration: tokio::sync::mpsc::UnboundedSender<HttpWorkerRegistration>,
        rate_limits: Arc<Mutex<crate::http_rate_limit::RateLimitTable>>,
    ) {
        self.http_worker = Some(HttpExecutionWorker {
            registration: Some(registration),
            rate_limits,
        });
    }

    pub fn enable_standalone_shutdown(&mut self) {
        self.standalone_shutdown = true;
    }
}

impl HostFunctions for ProcessHost {
    fn configure_entry_source(&mut self, entry_source: &Path) -> Result<(), String> {
        self.entry_directory = Some(
            entry_source
                .parent()
                .ok_or_else(|| "entry source has no parent directory".to_owned())?
                .to_path_buf(),
        );
        Ok(())
    }

    fn link(&mut self, modules: &[HostModule], types: &TypeStore) -> Result<(), String> {
        self.io_module = None;
        self.task_module = None;
        self.json_module = None;
        self.json_value = None;
        self.json_field = None;
        self.http_module = None;
        self.https_module = None;
        self.http_abi = None;
        self.http_router_module = None;
        self.http_route_index = None;
        self.rate_limiter.clear();
        self.database_module = None;
        self.database_abi = None;
        self.string_module = None;
        self.bytes_module = None;
        self.environment_module = None;
        self.process_args_module = None;
        self.clock_module = None;
        self.datetime_module = None;
        self.gc_module = None;
        self.filesystem_module = None;
        self.filesystem_async_module = None;
        self.filesystem_abi = None;
        self.url_module = None;
        self.crypto_module = None;
        self.markdown_module = None;
        self.encoding_module = None;
        self.compression_module = None;
        self.regexp_module = None;
        self.node_types_module = None;
        self.regular_expressions.clear();
        self.crypto_abi = None;
        self.crypto_signing_keys.clear();
        self.crypto_verifying_keys.clear();
        self.services = None;
        self.http_dispatcher = None;
        self.http_listeners.clear();
        for module in modules {
            validate_nominal_bindings(&module.spec, types)?;
            match module.spec.key.name.as_str() {
                IO_MODULE_NAME if module.spec == io_module() => {
                    self.io_module = Some(module.id);
                }
                TASK_MODULE_NAME if module.spec == task_module() => {
                    self.task_module = Some(module.id);
                }
                JSON_MODULE_NAME if module.spec == json_module() => {
                    let (json_value, json_field) = validate_json_value_layout(types)?;
                    self.json_module = Some(module.id);
                    self.json_value = Some(json_value);
                    self.json_field = Some(json_field);
                }
                HTTP_MODULE_NAME if module.spec == http_module() => {
                    let abi = validate_http_layout(types)?;
                    self.http_abi = Some(abi);
                    if self.services.is_none() {
                        self.services = Some(HostServiceRuntime::new(self.standalone_shutdown)?);
                    }
                    let services = self
                        .services
                        .as_ref()
                        .expect("service owner was initialized");
                    self.http_dispatcher
                        .get_or_insert_with(|| HttpDispatcher::new(services.event_sender())
                            .with_request_capabilities(abi.request_capabilities));
                    self.http_module = Some(module.id);
                }
                HTTPS_MODULE_NAME if module.spec == https_module() => {
                    if self.services.is_none() {
                        self.services = Some(HostServiceRuntime::new(self.standalone_shutdown)?);
                    }
                    self.https_module = Some(module.id);
                }
                HTTP_ROUTER_MODULE_NAME if module.spec == http_router_module() => {
                    self.http_route_index = Some(validate_http_route_index_layout(types)?);
                    self.http_router_module = Some(module.id);
                }
                DATABASE_MODULE_NAME if module.spec == database_module() => {
                    self.database_abi = Some(validate_database_layout(types)?);
                    if self.services.is_none() {
                        self.services = Some(HostServiceRuntime::new(self.standalone_shutdown)?);
                    }
                    self.database_module = Some(module.id);
                }
                STRING_MODULE_NAME if module.spec == string_module() => {
                    self.string_module = Some(module.id);
                }
                BYTES_MODULE_NAME if module.spec == bytes_module() => {
                    self.bytes_module = Some(module.id);
                }
                PROCESS_ARGS_MODULE_NAME if module.spec == process_args_module() => {
                    self.process_args_module = Some(module.id);
                }
                ENVIRONMENT_MODULE_NAME if module.spec == environment_module() => {
                    self.environment_module = Some(module.id);
                }
                CLOCK_MODULE_NAME if module.spec == clock_module() => {
                    self.clock_module = Some(module.id);
                    if self.services.is_none() {
                        self.services = Some(HostServiceRuntime::new(self.standalone_shutdown)?);
                    }
                }
                DATETIME_MODULE_NAME if module.spec == datetime_module() => {
                    self.datetime_module = Some(module.id);
                }
                GC_MODULE_NAME if module.spec == gc_module() => {
                    self.gc_module = Some(module.id);
                }
                FILESYSTEM_MODULE_NAME if module.spec == filesystem_module() => {
                    self.filesystem_abi = Some(validate_filesystem_layout(types)?);
                    self.filesystem_module = Some(module.id);
                }
                FILESYSTEM_ASYNC_MODULE_NAME if module.spec == filesystem_async_module() => {
                    if self.services.is_none() {
                        self.services = Some(HostServiceRuntime::new(self.standalone_shutdown)?);
                    }
                    self.filesystem_async_module = Some(module.id);
                }
                URL_MODULE_NAME if module.spec == url_module() => {
                    self.url_module = Some(module.id);
                }
                CRYPTO_MODULE_NAME if module.spec == crypto_module() => {
                    self.crypto_abi = Some(validate_crypto_layout(types)?);
                    self.crypto_module = Some(module.id);
                }
                NODE_TYPES_MODULE_NAME if module.spec == node_types_module() => {
                    self.node_types_module = Some(module.id);
                }
                REGEXP_MODULE_NAME if module.spec == regexp_module() => {
                    self.regexp_module = Some(module.id);
                }
                COMPRESSION_MODULE_NAME if module.spec == compression_module() => {
                    self.compression_module = Some(module.id);
                }
                ENCODING_MODULE_NAME if module.spec == encoding_module() => {
                    self.encoding_module = Some(module.id);
                }
                MARKDOWN_MODULE_NAME if module.spec == markdown_module() => {
                    self.markdown_module = Some(module.id);
                }
                IO_MODULE_NAME
                | TASK_MODULE_NAME
                | JSON_MODULE_NAME
                | HTTP_MODULE_NAME
                | HTTPS_MODULE_NAME
                | HTTP_ROUTER_MODULE_NAME
                | DATABASE_MODULE_NAME
                | STRING_MODULE_NAME
                | BYTES_MODULE_NAME
                | PROCESS_ARGS_MODULE_NAME
                | ENVIRONMENT_MODULE_NAME
                | CLOCK_MODULE_NAME
                | DATETIME_MODULE_NAME
                | GC_MODULE_NAME
                | FILESYSTEM_MODULE_NAME
                | FILESYSTEM_ASYNC_MODULE_NAME
                | URL_MODULE_NAME
                | CRYPTO_MODULE_NAME
                | NODE_TYPES_MODULE_NAME
                | REGEXP_MODULE_NAME
                | COMPRESSION_MODULE_NAME
                | ENCODING_MODULE_NAME
                | MARKDOWN_MODULE_NAME => {
                    return Err(format!(
                        "host ABI '{}' does not match this runtime",
                        module.spec.key.name
                    ));
                }
                _ => {
                    return Err(format!(
                        "this runtime does not provide host module '{}'",
                        module.spec.key.name
                    ));
                }
            }
        }
        Ok(())
    }

    fn call(
        &mut self,
        function: ResolvedValue,
        arguments: &[RuntimeValue],
        tasks: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String> {
        let ResolvedValue::Module(ModuleBinding::HostFunction(function)) = function else {
            return Err("host runtime received an unexpected callable".to_owned());
        };
        if Some(function.module()) == self.io_module {
            return call_io(function, arguments, self.debug_output);
        }
        if Some(function.module()) == self.task_module {
            return match (function.ordinal(), arguments) {
                (0, [RuntimeValue::Task(task)]) => Ok(RuntimeValue::Boolean(tasks.close_terminal_task(*task))),
                (1, [RuntimeValue::Task(task)]) => Ok(RuntimeValue::Boolean(tasks.task_is_ready(*task))),
                (0 | 1, [_]) => Ok(RuntimeValue::Boolean(false)),
                (ordinal @ 2..=4, [work]) => tasks.enqueue_callback(work, ordinal == 3, ordinal == 4)
                    .map_err(|error| format!("{error:?}")),
                _ => Err("intrinsic.task function identity or arguments are invalid".to_owned()),
            };
        }
        if Some(function.module()) == self.json_module {
            return call_json(
                function,
                arguments,
                self.json_value
                    .ok_or_else(|| "JSON host module is not linked".to_owned())?,
                self.json_field
                    .ok_or_else(|| "JSON host module is not linked".to_owned())?,
            );
        }
        if Some(function.module()) == self.http_module {
            return self.call_http(function, arguments, tasks);
        }
        if Some(function.module()) == self.https_module {
            return self.call_https(function, arguments, tasks);
        }
        if Some(function.module()) == self.http_router_module {
            return self.call_http_router(function, arguments, tasks);
        }
        if Some(function.module()) == self.database_module {
            return self.call_database(function, arguments, tasks);
        }
        if Some(function.module()) == self.string_module {
            return call_string(function, arguments, tasks);
        }
        if Some(function.module()) == self.bytes_module {
            return call_bytes(function, arguments);
        }
        if Some(function.module()) == self.process_args_module {
            return match (function.ordinal(), arguments) {
                (0, []) => Ok(RuntimeValue::Array(self.guest_arguments.clone())),
                _ => Err("intrinsic.processArgs arguments are invalid".to_owned()),
            };
        }
        if Some(function.module()) == self.environment_module {
            return self.call_environment(function, arguments);
        }
        if Some(function.module()) == self.clock_module {
            return self.call_clock(function, arguments, tasks);
        }
        if Some(function.module()) == self.datetime_module {
            return call_datetime(function, arguments);
        }
        if Some(function.module()) == self.gc_module {
            return call_gc(function, arguments);
        }
        if Some(function.module()) == self.filesystem_module {
            return self.call_filesystem(function, arguments);
        }
        if Some(function.module()) == self.filesystem_async_module {
            return self.call_filesystem_async(function, arguments, tasks);
        }
        if Some(function.module()) == self.url_module {
            return call_url(function, arguments);
        }
        if Some(function.module()) == self.crypto_module {
            return self.call_crypto(function, arguments, tasks);
        }
        if Some(function.module()) == self.node_types_module {
            return Err("intrinsic.nodeTypes requires a Node embedding host".to_owned());
        }
        if Some(function.module()) == self.regexp_module {
            return crate::regexp_runtime::call(&mut self.regular_expressions, function.ordinal(), arguments, tasks);
        }
        if Some(function.module()) == self.compression_module {
            return call_compression(function, arguments, tasks);
        }
        if Some(function.module()) == self.encoding_module {
            return call_encoding(function, arguments);
        }
        if Some(function.module()) == self.markdown_module {
            return call_markdown(function, arguments);
        }
        Err("host function identity is not linked to this runtime".to_owned())
    }

    fn wait_for_event(
        &mut self,
        timeout: Duration,
    ) -> Result<crate::execution::HostEventPoll, String> {
        Ok(self
            .services
            .as_ref()
            .map_or(crate::execution::HostEventPoll::Unavailable, |services| {
                services.poll_event(timeout)
            }))
    }

    fn complete_callback(
        &mut self,
        request: crate::execution::HostCallbackId,
        outcome: Result<RuntimeValue, String>,
    ) -> Result<(), String> {
        let dispatcher = self
            .http_dispatcher
            .as_ref()
            .ok_or_else(|| "HTTP callback completion has no linked HTTP host".to_owned())?;
        let abi = self
            .http_abi
            .ok_or_else(|| "HTTP callback completion has no linked ABI".to_owned())?;
        let outcome = outcome.and_then(|value| match value {
            RuntimeValue::Null => Ok(None),
            value => runtime_http_response(value, abi).map(Some),
        });
        dispatcher.complete_handler(request, outcome)
    }
}

impl ProcessHost {
    fn call_https(
        &mut self,
        function: HostFunctionId,
        arguments: &[RuntimeValue],
        tasks: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String> {
        if function.ordinal() != 0 {
            return Err("intrinsic.https function identity is invalid".to_owned());
        }
        let [
            RuntimeValue::String(metadata_path),
            RuntimeValue::Bytes(options),
        ] = arguments
        else {
            return Err("intrinsic.https.transfer received invalid arguments".to_owned());
        };
        let scope = tasks
            .cancellation_scope()
            .ok_or_else(|| "HTTPS task has no cancellation scope".to_owned())?
            .downgrade();
        let cwd = self
            .current_directory
            .clone()
            .ok_or_else(|| "process working directory is unavailable".to_owned())?;
        let task = tasks
            .create_pending_task_for_call()
            .map_err(|_| "could not create HTTPS task".to_owned())?;
        let submitted = self
            .services
            .as_mut()
            .ok_or_else(|| "host service runtime was not initialized".to_owned())?
            .submit_https_transfer(metadata_path.to_string(), options.clone(), cwd, scope, task);
        settle_host_task_submission(tasks, task, submitted)?;
        Ok(RuntimeValue::Task(task))
    }

    fn call_crypto(
        &mut self,
        function: HostFunctionId,
        arguments: &[RuntimeValue],
        tasks: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String> {
        let abi = self
            .crypto_abi
            .ok_or_else(|| "cryptography host module is not linked".to_owned())?;
        match (function.ordinal(), arguments) {
            (
                0,
                [
                    RuntimeValue::String(seed_hex),
                    RuntimeValue::String(public_hex),
                ],
            ) => {
                let seed = decode_hex(seed_hex, 32)?;
                let public_key = decode_hex(public_hex, 32)?;
                let key_pair = ring::signature::Ed25519KeyPair::from_seed_and_public_key(
                    &seed,
                    &public_key,
                )
                .map_err(|_| "Ed25519 private seed and public key do not match".to_owned())?;
                let token = self.allocate_crypto_token()?;
                self.crypto_signing_keys.insert(token, Arc::new(key_pair));
                Ok(crypto_capability(abi.signing_key, token))
            }
            (1, [RuntimeValue::String(public_hex)]) => {
                let public_key = decode_hex(public_hex, 32)?;
                let token = self.allocate_crypto_token()?;
                self.crypto_verifying_keys
                    .insert(token, Arc::from(public_key));
                Ok(crypto_capability(abi.verifying_key, token))
            }
            (2, [key, RuntimeValue::String(message)]) => {
                let token = crypto_token(key, abi.signing_key)?;
                let key_pair = self
                    .crypto_signing_keys
                    .get(&token)
                    .ok_or_else(|| "Ed25519 signing capability is invalid".to_owned())?;
                let signature = key_pair.sign(message.as_bytes());
                Ok(RuntimeValue::String(Arc::from(
                    URL_SAFE_NO_PAD.encode(signature.as_ref()),
                )))
            }
            (
                3,
                [
                    key,
                    RuntimeValue::String(message),
                    RuntimeValue::String(signature),
                ],
            ) => {
                let token = crypto_token(key, abi.verifying_key)?;
                let public_key = self
                    .crypto_verifying_keys
                    .get(&token)
                    .ok_or_else(|| "Ed25519 verification capability is invalid".to_owned())?;
                let valid = URL_SAFE_NO_PAD
                    .decode(signature.as_bytes())
                    .ok()
                    .is_some_and(|signature| {
                        ring::signature::UnparsedPublicKey::new(
                            &ring::signature::ED25519,
                            public_key.as_ref(),
                        )
                        .verify(message.as_bytes(), &signature)
                        .is_ok()
                    });
                Ok(RuntimeValue::Boolean(valid))
            }
            (4, [RuntimeValue::String(message)]) => {
                let digest = ring::digest::digest(&ring::digest::SHA256, message.as_bytes());
                Ok(RuntimeValue::String(Arc::from(hex_encode(digest.as_ref()))))
            }
            (5, [RuntimeValue::Integer(byte_count)]) => {
                let byte_count = usize::try_from(*byte_count)
                    .ok()
                    .filter(|count| (1..=4096).contains(count))
                    .ok_or_else(|| {
                        "secure random token length must be between 1 and 4096 bytes".to_owned()
                    })?;
                let mut bytes = vec![0; byte_count];
                ring::rand::SystemRandom::new()
                    .fill(&mut bytes)
                    .map_err(|_| "operating system secure random source failed".to_owned())?;
                Ok(RuntimeValue::String(Arc::from(
                    URL_SAFE_NO_PAD.encode(bytes),
                )))
            }
            (6, []) => {
                let mut bytes = [0; 16];
                ring::rand::SystemRandom::new()
                    .fill(&mut bytes)
                    .map_err(|_| "operating system secure random source failed".to_owned())?;
                bytes[6] = (bytes[6] & 0x0f) | 0x40;
                bytes[8] = (bytes[8] & 0x3f) | 0x80;
                let uuid = format!(
                    "{:02x}{:02x}{:02x}{:02x}-{:02x}{:02x}-{:02x}{:02x}-{:02x}{:02x}-{:02x}{:02x}{:02x}{:02x}{:02x}{:02x}",
                    bytes[0],
                    bytes[1],
                    bytes[2],
                    bytes[3],
                    bytes[4],
                    bytes[5],
                    bytes[6],
                    bytes[7],
                    bytes[8],
                    bytes[9],
                    bytes[10],
                    bytes[11],
                    bytes[12],
                    bytes[13],
                    bytes[14],
                    bytes[15]
                );
                Ok(RuntimeValue::String(Arc::from(uuid)))
            }
            (7, [RuntimeValue::String(value)]) => Ok(RuntimeValue::String(Arc::from(
                URL_SAFE_NO_PAD.encode(value.as_bytes()),
            ))),
            (8, [RuntimeValue::String(value)]) => {
                let decoded = URL_SAFE_NO_PAD
                    .decode(value.as_bytes())
                    .ok()
                    .and_then(|bytes| String::from_utf8(bytes).ok())
                    .map_or(RuntimeValue::Null, |value| {
                        RuntimeValue::String(Arc::from(value))
                    });
                Ok(decoded)
            }
            (9, [RuntimeValue::String(password), RuntimeValue::String(hash)]) => {
                let task = tasks.create_pending_task_for_call().map_err(|error| {
                    format!(
                        "could not create bcrypt verification task: {:?}",
                        error.kind
                    )
                })?;
                if self.services.is_none() {
                    self.services = Some(HostServiceRuntime::new(self.standalone_shutdown)?);
                }
                let submitted = self
                    .services
                    .as_mut()
                    .expect("service owner was initialized")
                    .submit_bcrypt_verify(password.to_string(), hash.to_string(), task);
                settle_host_task_submission(tasks, task, submitted)
            }
            (10, []) => {
                let mut seed = [0; 32];
                ring::rand::SystemRandom::new()
                    .fill(&mut seed)
                    .map_err(|_| "operating system secure random source failed".to_owned())?;
                let key_pair = ring::signature::Ed25519KeyPair::from_seed_unchecked(&seed)
                    .map_err(|_| "could not create an Ed25519 signing key".to_owned())?;
                let public = key_pair.public_key().as_ref();
                let mut private = seed.to_vec();
                private.extend_from_slice(public);
                Ok(RuntimeValue::String(Arc::from(format!(
                    "{}|{}",
                    hex_encode(public),
                    hex_encode(&private)
                ))))
            }
            (11, [RuntimeValue::Bytes(key), RuntimeValue::Bytes(message)]) => {
                Ok(RuntimeValue::Bytes(hmac_sha256_bytes(key, message)))
            }
            (12, [RuntimeValue::String(message)]) => {
                let digest = ring::digest::digest(
                    &ring::digest::SHA1_FOR_LEGACY_USE_ONLY,
                    message.as_bytes(),
                );
                Ok(RuntimeValue::String(Arc::from(
                    STANDARD_NO_PAD.encode(digest.as_ref()),
                )))
            }
            (13, [RuntimeValue::Bytes(message)]) => {
                let digest = ring::digest::digest(&ring::digest::SHA1_FOR_LEGACY_USE_ONLY, message);
                Ok(RuntimeValue::String(Arc::from(
                    STANDARD_NO_PAD.encode(digest.as_ref()),
                )))
            }
            _ => Err("intrinsic.crypto received invalid arguments".to_owned()),
        }
    }

    fn allocate_crypto_token(&mut self) -> Result<i64, String> {
        if self.crypto_signing_keys.len() + self.crypto_verifying_keys.len()
            >= MAX_CRYPTO_KEY_CAPABILITIES
        {
            return Err("cryptographic key capability limit has been reached".to_owned());
        }
        let random = ring::rand::SystemRandom::new();
        for _ in 0..32 {
            let mut bytes = [0; 8];
            random
                .fill(&mut bytes)
                .map_err(|_| "operating system secure random source failed".to_owned())?;
            let token = (u64::from_le_bytes(bytes) & i64::MAX as u64) as i64;
            if token > 1
                && !self.crypto_signing_keys.contains_key(&token)
                && !self.crypto_verifying_keys.contains_key(&token)
            {
                return Ok(token);
            }
        }
        Err("could not allocate a unique cryptographic capability ID".to_owned())
    }

    fn run_filesystem_mutation(
        &self,
        cwd: &Path,
        operation: crate::filesystem_runtime::AsyncOperation,
        raw_path: &str,
        contents: &[u8],
    ) -> Result<bool, String> {
        if let Some(services) = &self.services {
            return services.run_filesystem_sync(cwd, operation, raw_path, contents);
        }
        let path = crate::filesystem_runtime::resolve_path(cwd, raw_path)
            .map_err(|error| error.to_string())?;
        match operation {
            crate::filesystem_runtime::AsyncOperation::WriteBytes => {
                crate::filesystem_runtime::write_bytes(&path, contents)
                    .map(|()| true)
                    .map_err(|error| error.to_string())
            }
            crate::filesystem_runtime::AsyncOperation::WriteBytesNew => {
                crate::filesystem_runtime::write_bytes_new(&path, contents)
                    .map_err(|error| error.to_string())
            }
            crate::filesystem_runtime::AsyncOperation::RemoveFile => {
                crate::filesystem_runtime::remove_file(&path).map_err(|error| error.to_string())
            }
            _ => Err("unsupported synchronous filesystem mutation".to_owned()),
        }
    }

    fn call_filesystem(
        &self,
        function: HostFunctionId,
        arguments: &[RuntimeValue],
    ) -> Result<RuntimeValue, String> {
        let cwd = self
            .current_directory
            .as_deref()
            .ok_or_else(|| "process working directory is unavailable".to_owned())?;
        let path_string = |path: &Path| {
            path.to_str()
                .map(|value| RuntimeValue::String(Arc::from(value)))
                .ok_or_else(|| {
                    "filesystem path cannot be represented as a VJ UTF-8 string".to_owned()
                })
        };
        match function.ordinal() {
            0 if arguments.is_empty() => {
                path_string(self.entry_directory.as_deref().ok_or_else(|| {
                    "host was not configured with an entry source path".to_owned()
                })?)
            }
            1 if arguments.is_empty() => path_string(
                self.current_directory
                    .as_deref()
                    .ok_or_else(|| "process working directory is unavailable".to_owned())?,
            ),
            2 if arguments.len() == 1 => {
                let absolute = crate::filesystem_runtime::absolute_path(
                    cwd,
                    match &arguments[0] {
                        RuntimeValue::String(path) => path,
                        _ => unreachable!(),
                    },
                )
                .map_err(|error| format!("could not make path absolute: {error}"))?;
                path_string(&absolute)
            }
            3 if arguments.len() == 1 => {
                let path = crate::filesystem_runtime::resolve_path(
                    cwd,
                    match &arguments[0] {
                        RuntimeValue::String(path) => path,
                        _ => unreachable!(),
                    },
                )
                .map_err(|error| format!("could not resolve filesystem path: {error}"))?;
                let canonical = std::fs::canonicalize(path)
                    .map_err(|error| format!("could not canonicalize path: {error}"))?;
                path_string(&canonical)
            }
            4 if arguments.len() == 1 => crate::filesystem_runtime::resolve_path(
                cwd,
                match &arguments[0] {
                    RuntimeValue::String(path) => path,
                    _ => unreachable!(),
                },
            )
            .and_then(|path| crate::filesystem_runtime::exists(&path))
            .map(RuntimeValue::Boolean)
            .map_err(|error| format!("could not inspect path existence: {error}")),
            5 if arguments.len() == 1 => {
                let path = crate::filesystem_runtime::resolve_path(
                    cwd,
                    match &arguments[0] {
                        RuntimeValue::String(path) => path,
                        _ => unreachable!(),
                    },
                )
                .map_err(|error| format!("could not resolve filesystem path: {error}"))?;
                let metadata = crate::filesystem_runtime::metadata(&path)
                    .map_err(|error| format!("could not read filesystem metadata: {error}"))?;
                let length = i64::try_from(metadata.len())
                    .map_err(|_| "filesystem entry size exceeds VJ integer range".to_owned())?;
                let modified = metadata
                    .modified()
                    .ok()
                    .and_then(system_time_unix_seconds)
                    .map_or(RuntimeValue::Null, RuntimeValue::Integer);
                let modified_milliseconds = metadata
                    .modified()
                    .ok()
                    .and_then(system_time_unix_milliseconds)
                    .map_or(RuntimeValue::Null, RuntimeValue::Integer);
                let declaration = self
                    .filesystem_abi
                    .ok_or_else(|| "filesystem host ABI is not linked".to_owned())?
                    .metadata;
                Ok(RuntimeValue::Struct {
                    declaration,
                    type_arguments: Arc::from([]),
                    fields: Arc::from([
                        (
                            "isFile".to_owned(),
                            RuntimeValue::Boolean(metadata.is_file()),
                        ),
                        (
                            "isDirectory".to_owned(),
                            RuntimeValue::Boolean(metadata.is_dir()),
                        ),
                        ("length".to_owned(), RuntimeValue::Integer(length)),
                        ("modifiedUnixSeconds".to_owned(), modified),
                        ("modifiedUnixMilliseconds".to_owned(), modified_milliseconds),
                    ]),
                })
            }
            6 | 7 if arguments.len() == 1 => {
                let path = crate::filesystem_runtime::resolve_path(
                    cwd,
                    match &arguments[0] {
                        RuntimeValue::String(path) => path,
                        _ => unreachable!(),
                    },
                )
                .map_err(|error| format!("could not resolve filesystem path: {error}"))?;
                let result = if function.ordinal() == 6 {
                    crate::filesystem_runtime::is_file(&path)
                } else {
                    crate::filesystem_runtime::is_directory(&path)
                };
                result
                    .map(RuntimeValue::Boolean)
                    .map_err(|error| format!("could not inspect filesystem entry: {error}"))
            }
            8 if arguments.len() == 1 => {
                let path = crate::filesystem_runtime::resolve_path(
                    cwd,
                    match &arguments[0] {
                        RuntimeValue::String(path) => path,
                        _ => unreachable!(),
                    },
                )
                .map_err(|error| format!("could not resolve filesystem path: {error}"))?;
                crate::filesystem_runtime::create_directory(&path)
                    .map(RuntimeValue::Boolean)
                    .map_err(|error| format!("could not create directory: {error}"))
            }
            9 if arguments.len() == 2 => {
                let [RuntimeValue::String(path), RuntimeValue::Bytes(contents)] = arguments else {
                    return Err("std.fs.writeBytes expects a path and Bytes value".to_owned());
                };
                self.run_filesystem_mutation(
                    cwd,
                    crate::filesystem_runtime::AsyncOperation::WriteBytes,
                    path,
                    contents,
                )
                .map(RuntimeValue::Boolean)
                .map_err(|error| format!("could not write filesystem file: {error}"))
            }
            10 if arguments.len() == 2 => {
                let [RuntimeValue::String(path), RuntimeValue::Bytes(contents)] = arguments else {
                    return Err("std.fs.writeBytesNew expects a path and Bytes value".to_owned());
                };
                self.run_filesystem_mutation(
                    cwd,
                    crate::filesystem_runtime::AsyncOperation::WriteBytesNew,
                    path,
                    contents,
                )
                .map(RuntimeValue::Boolean)
                .map_err(|error| format!("could not write new filesystem file: {error}"))
            }
            11 if arguments.len() == 1 => {
                let raw_path = match &arguments[0] {
                    RuntimeValue::String(path) => path,
                    _ => unreachable!(),
                };
                self.run_filesystem_mutation(
                    cwd,
                    crate::filesystem_runtime::AsyncOperation::RemoveFile,
                    raw_path,
                    &[],
                )
                .map(RuntimeValue::Boolean)
                .map_err(|error| format!("could not remove filesystem file: {error}"))
            }
            12 if arguments.len() == 1 => {
                let path = crate::filesystem_runtime::resolve_path(
                    cwd,
                    match &arguments[0] {
                        RuntimeValue::String(path) => path,
                        _ => unreachable!(),
                    },
                )
                .map_err(|error| format!("could not resolve filesystem path: {error}"))?;
                crate::filesystem_runtime::read_text(&path)
                    .map(|contents| RuntimeValue::String(Arc::from(contents)))
                    .map_err(|error| format!("could not read filesystem text: {error}"))
            }
            _ => Err("intrinsic.fs function identity or arguments are invalid".to_owned()),
        }
    }

    fn call_filesystem_async(
        &mut self,
        function: HostFunctionId,
        arguments: &[RuntimeValue],
        tasks: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String> {
        let operation = match function.ordinal() {
            0 => crate::filesystem_runtime::AsyncOperation::Exists,
            1 => crate::filesystem_runtime::AsyncOperation::IsFile,
            2 => crate::filesystem_runtime::AsyncOperation::IsDirectory,
            3 => crate::filesystem_runtime::AsyncOperation::CreateDirectory,
            4 => crate::filesystem_runtime::AsyncOperation::WriteBytes,
            5 => crate::filesystem_runtime::AsyncOperation::WritePrivateBytes,
            6 => crate::filesystem_runtime::AsyncOperation::WriteBytesNew,
            7 => crate::filesystem_runtime::AsyncOperation::RemoveFile,
            8 => crate::filesystem_runtime::AsyncOperation::CommitFile,
            9 => crate::filesystem_runtime::AsyncOperation::TryLock,
            10 => crate::filesystem_runtime::AsyncOperation::Unlock,
            _ => return Err("intrinsic.fsAsync function identity is invalid".to_owned()),
        };
        let (path, contents) = match arguments {
            [RuntimeValue::String(path)] => (path.to_string(), bytes::Bytes::new()),
            [RuntimeValue::String(path), RuntimeValue::Bytes(contents)] => {
                (path.to_string(), contents.clone())
            }
            _ => return Err("intrinsic.fsAsync received invalid arguments".to_owned()),
        };
        let scope = tasks
            .cancellation_scope()
            .ok_or_else(|| "filesystem task has no cancellation scope".to_owned())?
            .downgrade();
        let cwd = self
            .current_directory
            .clone()
            .ok_or_else(|| "process working directory is unavailable".to_owned())?;
        if self.services.is_none() {
            return Err("host service runtime was not initialized".to_owned());
        }
        let task = tasks
            .create_pending_task_for_call()
            .map_err(|_| "could not create filesystem task".to_owned())?;
        let submitted = self
            .services
            .as_mut()
            .expect("filesystem service availability was checked")
            .submit_filesystem(operation, path, contents, cwd, scope, task);
        settle_host_task_submission(tasks, task, submitted)?;
        Ok(RuntimeValue::Task(task))
    }

    fn call_clock(
        &mut self,
        function: HostFunctionId,
        arguments: &[RuntimeValue],
        tasks: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String> {
        match (function.ordinal(), arguments) {
            (0, []) => {
                let duration = SystemTime::now()
                    .duration_since(UNIX_EPOCH)
                    .map_err(|error| format!("system clock is before the Unix epoch: {error}"))?;
                i64::try_from(duration.as_secs())
                    .map(RuntimeValue::Integer)
                    .map_err(|_| "Unix timestamp exceeds the integer range".to_owned())
            }
            (1, []) => {
                let duration = SystemTime::now()
                    .duration_since(UNIX_EPOCH)
                    .map_err(|error| format!("system clock is before the Unix epoch: {error}"))?;
                i64::try_from(duration.as_millis())
                    .map(RuntimeValue::Integer)
                    .map_err(|_| "Unix timestamp exceeds the integer range".to_owned())
            }
            (2, []) => i64::try_from(process_monotonic_milliseconds())
                .map(RuntimeValue::Integer)
                .map_err(|_| "monotonic clock exceeds the integer range".to_owned()),
            (3, [RuntimeValue::Integer(milliseconds)]) => {
                let milliseconds = u64::try_from(*milliseconds)
                    .map_err(|_| "sleep duration must be non-negative".to_owned())?;
                let duration = Duration::from_millis(milliseconds);
                let task = tasks
                    .create_pending_task_for_call()
                    .map_err(|error| format!("could not create sleep task: {:?}", error.kind))?;
                let submitted = self
                    .services
                    .as_mut()
                    .ok_or_else(|| "host service runtime was not initialized".to_owned())?
                    .submit_sleep(duration, task);
                settle_host_task_submission(tasks, task, submitted)
            }
            _ => Err("intrinsic.clock received invalid arguments".to_owned()),
        }
    }

    fn call_environment(
        &mut self,
        function: HostFunctionId,
        arguments: &[RuntimeValue],
    ) -> Result<RuntimeValue, String> {
        let invalid = || "intrinsic.env received invalid arguments".to_owned();
        let name = |index: usize| match arguments.get(index) {
            Some(RuntimeValue::String(value)) => {
                validate_environment_name(value).map(|()| value.as_ref())
            }
            _ => Err(invalid()),
        };
        match function.ordinal() {
            0 if arguments.len() == 1 => Ok(RuntimeValue::String(Arc::from(
                self.environment.get(name(0)?).map_or("", String::as_str),
            ))),
            1 if arguments.len() == 1 => Ok(self
                .environment
                .get(name(0)?)
                .map_or(RuntimeValue::Null, |value| {
                    RuntimeValue::String(Arc::from(value.as_str()))
                })),
            2 if arguments.len() == 2 => {
                let key = name(0)?.to_owned();
                let Some(RuntimeValue::String(value)) = arguments.get(1) else {
                    return Err(invalid());
                };
                if value.contains('\0') {
                    return Err("environment value cannot contain NUL".to_owned());
                }
                self.environment.insert(key, value.to_string());
                self.environment_generation = self.environment_generation.saturating_add(1);
                Ok(RuntimeValue::Null)
            }
            3 if arguments.len() == 1 => {
                let removed = self.environment.remove(name(0)?).is_some();
                if removed {
                    self.environment_generation = self.environment_generation.saturating_add(1);
                }
                Ok(RuntimeValue::Boolean(removed))
            }
            4 if arguments.is_empty() => Ok(RuntimeValue::Integer(self.environment_generation)),
            _ => Err(invalid()),
        }
    }

    fn call_database(
        &mut self,
        function: HostFunctionId,
        arguments: &[RuntimeValue],
        tasks: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String> {
        let abi = self
            .database_abi
            .ok_or_else(|| "database host ABI is not linked".to_owned())?;
        let services = self
            .services
            .as_mut()
            .ok_or_else(|| "host service runtime was not initialized".to_owned())?;
        let result = match function.ordinal() {
            0 => {
                let [RuntimeValue::String(url)] = arguments else {
                    return Err("intrinsic.db.openDatabase expects a URL string".to_owned());
                };
                let task = tasks.create_pending_task_for_call().map_err(|error| {
                    format!("could not create database-open task: {:?}", error.kind)
                })?;
                let submitted = services.submit_database_open(url.to_string(), task);
                settle_host_task_submission(tasks, task, submitted)?
            }
            13 => {
                let [
                    capability,
                    RuntimeValue::String(sql),
                    RuntimeValue::Array(parameters),
                ] = arguments
                else {
                    return Err(
                        "intrinsic.db.queryDatabaseSync expects Database, SQL, and parameters"
                            .to_owned(),
                    );
                };
                let token = database_token(capability, abi)?;
                let parameters = parameters
                    .iter()
                    .map(|value| runtime_database_parameter(value, abi))
                    .collect::<Result<Vec<_>, _>>()?;
                let rows = services.query_database_sync(token, sql.to_string(), parameters)?;
                tasks.materialize_host_result(&rows).ok_or_else(|| {
                    "synchronous database query result differs from its checked signature"
                        .to_owned()
                })?
            }
            14 => {
                let [
                    capability,
                    RuntimeValue::Array(statements),
                    RuntimeValue::Array(parameter_rows),
                ] = arguments
                else {
                    return Err("intrinsic.db.executeDatabaseBatchOrNull expects Database, statements, and parameter rows".to_owned());
                };
                let token = database_token(capability, abi)?;
                if statements.is_empty() || statements.len() != parameter_rows.len() {
                    return Err(
                        "database batch requires matching nonempty statements and parameter rows"
                            .to_owned(),
                    );
                }
                let batch = statements
                    .iter()
                    .zip(parameter_rows.iter())
                    .map(|(statement, row)| {
                        let RuntimeValue::String(statement) = statement else {
                            return Err("database batch statement is not a string".to_owned());
                        };
                        let RuntimeValue::Array(parameters) = row else {
                            return Err("database batch parameter row is not an array".to_owned());
                        };
                        let parameters = parameters
                            .iter()
                            .map(|value| runtime_database_parameter(value, abi))
                            .collect::<Result<Vec<_>, _>>()?;
                        Ok((statement.to_string(), parameters))
                    })
                    .collect::<Result<Vec<_>, String>>()?;
                let task = tasks.create_pending_task_for_call().map_err(|error| {
                    format!("could not create database-batch task: {:?}", error.kind)
                })?;
                let scope = tasks
                    .cancellation_scope()
                    .ok_or_else(|| "database batch has no cancellation scope".to_owned())?
                    .downgrade();
                let submitted = services.submit_database_batch_or_null(token, batch, scope, task);
                settle_host_task_submission(tasks, task, submitted)?
            }
            15 => {
                let [capability] = arguments else {
                    return Err("intrinsic.db.observeDatabaseRevision expects Database".to_owned());
                };
                let token = database_token(capability, abi)?;
                services
                    .observe_database_revision(token)
                    .map_or(RuntimeValue::Null, RuntimeValue::Integer)
            }
            1 | 2 | 5 | 6 | 9 | 10 | 11 | 12 => {
                let [
                    capability,
                    RuntimeValue::String(sql),
                    RuntimeValue::Array(parameters),
                ] = arguments
                else {
                    return Err(
                        "intrinsic.db query/execute expects Database, SQL, and parameters"
                            .to_owned(),
                    );
                };
                let token = if matches!(function.ordinal(), 5 | 6 | 11 | 12) {
                    transaction_token(capability, abi)?
                } else {
                    database_token(capability, abi)?
                };
                let parameters = parameters
                    .iter()
                    .map(|value| runtime_database_parameter(value, abi))
                    .collect::<Result<Vec<_>, _>>()?;
                let scope = tasks
                    .cancellation_scope()
                    .ok_or_else(|| "database operation has no cancellation scope".to_owned())?
                    .downgrade();
                let task = tasks.create_pending_task_for_call().map_err(|error| {
                    format!("could not create database-operation task: {:?}", error.kind)
                })?;
                let submitted = match function.ordinal() {
                    1 => services.submit_database_query(
                        token,
                        sql.to_string(),
                        parameters,
                        scope.clone(),
                        task,
                    ),
                    9 => services.submit_database_query_or_null(
                        token,
                        sql.to_string(),
                        parameters,
                        scope.clone(),
                        task,
                    ),
                    10 => services.submit_database_execute_or_null(
                        token,
                        sql.to_string(),
                        parameters,
                        scope.clone(),
                        task,
                    ),
                    11 => services.submit_database_transaction_execute_or_null(
                        token,
                        sql.to_string(),
                        parameters,
                        scope.clone(),
                        task,
                    ),
                    12 => services.submit_database_transaction_query_or_null(
                        token,
                        sql.to_string(),
                        parameters,
                        scope.clone(),
                        task,
                    ),
                    2 => services.submit_database_execute(
                        token,
                        sql.to_string(),
                        parameters,
                        scope,
                        task,
                    ),
                    5 => services.submit_database_transaction_query(
                        token,
                        sql.to_string(),
                        parameters,
                        scope.clone(),
                        task,
                    ),
                    6 => services.submit_database_transaction_execute(
                        token,
                        sql.to_string(),
                        parameters,
                        scope,
                        task,
                    ),
                    _ => unreachable!(),
                };
                settle_host_task_submission(tasks, task, submitted)?
            }
            3 => {
                let [database] = arguments else {
                    return Err("intrinsic.db.closeDatabase expects a Database".to_owned());
                };
                let token = database_token(database, abi)?;
                let task = tasks.create_pending_task_for_call().map_err(|error| {
                    format!("could not create database-close task: {:?}", error.kind)
                })?;
                let submitted = services.submit_database_close(token, task);
                settle_host_task_submission(tasks, task, submitted)?
            }
            4 => {
                let [database] = arguments else {
                    return Err(
                        "intrinsic.db.beginDatabaseTransaction expects a Database".to_owned()
                    );
                };
                let token = database_token(database, abi)?;
                let scope = tasks
                    .cancellation_scope()
                    .ok_or_else(|| {
                        "database transaction begin has no cancellation scope".to_owned()
                    })?
                    .downgrade();
                let task = tasks.create_pending_task_for_call().map_err(|error| {
                    format!(
                        "could not create database-transaction task: {:?}",
                        error.kind
                    )
                })?;
                let submitted = services.submit_database_transaction_begin(token, scope, task);
                settle_host_task_submission(tasks, task, submitted)?
            }
            7 | 8 => {
                let [transaction] = arguments else {
                    return Err(
                        "intrinsic.db transaction completion expects a Transaction".to_owned()
                    );
                };
                let token = transaction_token(transaction, abi)?;
                let scope = tasks
                    .cancellation_scope()
                    .ok_or_else(|| {
                        "database transaction finish has no cancellation scope".to_owned()
                    })?
                    .downgrade();
                let task = tasks.create_pending_task_for_call().map_err(|error| {
                    format!(
                        "could not create database-transaction task: {:?}",
                        error.kind
                    )
                })?;
                let submitted = services.submit_database_transaction_finish(
                    token,
                    function.ordinal() == 7,
                    scope,
                    task,
                );
                settle_host_task_submission(tasks, task, submitted)?
            }
            _ => return Err("intrinsic.db function identity is invalid".to_owned()),
        };
        Ok(result)
    }

    fn call_http(
        &mut self,
        function: HostFunctionId,
        arguments: &[RuntimeValue],
        tasks: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String> {
        if function.ordinal() == 1 {
            return self.call_http_rate_limit_consume(arguments);
        }
        if matches!(function.ordinal(), 18..=20) {
            let [stream] = arguments else {
                return Err("intrinsic.http request body operation expects a stream".to_owned());
            };
            let RuntimeValue::Struct { declaration, fields, .. } = stream else {
                return Err("invalid HTTP request body stream".to_owned());
            };
            if Some(*declaration) != tasks.external_nominal_declaration(&http_type_key("RequestBodyStream")) {
                return Err("HTTP request body stream has the wrong nominal type".to_owned());
            }
            let token = runtime_integer_field(fields, "token")?;
            let dispatcher = self.http_dispatcher.as_ref()
                .ok_or_else(|| "HTTP dispatcher is not linked".to_owned())?;
            if function.ordinal() == 20 {
                let trailers = dispatcher.request_trailers(token, tasks.current_host_request())?;
                return Ok(RuntimeValue::Array(Arc::new(trailers.iter()
                    .map(|value| RuntimeValue::String(Arc::from(value.as_str()))).collect())));
            }
            let task = tasks.create_pending_task_for_call().map_err(|error| format!("{error:?}"))?;
            let outcome = dispatcher.read_request_body(token, tasks.current_host_request(), function.ordinal() == 19)
                .map(RuntimeValue::Bytes)
                .map_err(host_http_error);
            tasks.settle_created_task(task, outcome)
                .map_err(|error| format!("{error:?}"))?;
            return Ok(RuntimeValue::Task(task));
        }
        if matches!(function.ordinal(), 15..=17 | 26..=31) {
            return self.call_http_listener(function.ordinal(), arguments, tasks);
        }
        if matches!(function.ordinal(), 5..=12 | 21..=25) {
            return self.call_live_http(function.ordinal(), arguments, tasks);
        }
        if !matches!(function.ordinal(), 0 | 2 | 4) {
            return Err("intrinsic.http operation is unavailable in the Rust HTTP transport".to_owned());
        }
        let abi = self
            .http_abi
            .ok_or_else(|| "HTTP host ABI is not linked".to_owned())?;
        let [
            RuntimeValue::Struct {
                declaration,
                fields: config_fields,
                ..
            },
            callback @ (RuntimeValue::Closure(_) | RuntimeValue::Function(_)),
        ] = arguments
        else {
            return Err("intrinsic.http.serveHttp expects ServerConfig and a handler".to_owned());
        };
        if *declaration != abi.config {
            return Err("HTTP server configuration has the wrong nominal type".to_owned());
        }
        let host = runtime_string_field(config_fields, "host")?;
        let port = runtime_integer_field(config_fields, "port")?;
        let max_request_body_bytes = runtime_integer_field(config_fields, "maxRequestBodyBytes")?;
        let max_request_body_bytes =
            crate::http_request_limits::configured_limit(max_request_body_bytes)?;
        let port = u16::try_from(port)
            .map_err(|_| "HTTP port must be in the range 0..65535".to_owned())?;
        let address = (host.as_str(), port)
            .to_socket_addrs()
            .map_err(|error| format!("could not resolve HTTP listen host '{host}': {error}"))?
            .next()
            .ok_or_else(|| format!("HTTP listen host '{host}' resolved to no addresses"))?;
        if matches!(function.ordinal(), 2 | 4) {
            return self.listen_http(address, max_request_body_bytes, callback, function.ordinal() == 4, tasks);
        }
        let task = tasks
            .create_pending_task_for_call()
            .map_err(|error| format!("could not create HTTP service task: {:?}", error.kind))?;
        let callback_handle = tasks
            .retain_callback(callback)
            .map_err(|error| format!("could not retain HTTP handler: {:?}", error.kind))?;
        let dispatcher = self
            .http_dispatcher
            .as_mut()
            .ok_or_else(|| "HTTP runtime was not initialized".to_owned())?;
        let services = self
            .services
            .as_mut()
            .ok_or_else(|| "host service runtime was not initialized".to_owned())?;
        let submitted = if let Some(worker) = &mut self.http_worker {
            worker
                .registration
                .take()
                .ok_or_else(|| "HTTP execution worker already registered".to_owned())
                .and_then(|registration| {
                    registration
                        .send(HttpWorkerRegistration {
                            address,
                            max_request_body_bytes,
                            dispatcher: dispatcher.clone(),
                            callback: callback_handle,
                            task,
                            event_sender: services.event_sender(),
                        })
                        .map_err(|_| "HTTP worker supervisor closed registration".to_owned())
                })
        } else {
            services.submit_http(
                address,
                max_request_body_bytes,
                callback_handle,
                task,
                dispatcher.clone(),
            )
        };
        if let Err(message) = submitted {
            tasks.release_callback(callback_handle).map_err(|error| {
                format!("could not release failed HTTP handler: {:?}", error.kind)
            })?;
            tasks
                .settle_created_task(
                    task,
                    Err(host_http_error(message)),
                )
                .map_err(|error| {
                    format!(
                        "could not settle failed HTTP service task: {:?}",
                        error.kind
                    )
                })?;
        }
        Ok(RuntimeValue::Task(task))
    }

    fn call_live_http(
        &mut self,
        ordinal: usize,
        arguments: &[RuntimeValue],
        context: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String> {
        let Some(RuntimeValue::Struct { declaration, fields, .. }) = arguments.first() else {
            return Err("live HTTP response operation expects a ResponseHandle".to_owned());
        };
        if context.external_nominal_declaration(&http_type_key("ResponseHandle")) != Some(*declaration) {
            return Err("HTTP response handle has the wrong nominal type".to_owned());
        }
        let token = runtime_integer_field(fields, "token")?;
        let dispatcher = self.http_dispatcher.as_ref().ok_or("HTTP dispatcher is not linked")?;
        let owner = context.current_host_request();
        let header_type = self.http_abi.ok_or("HTTP host ABI is not linked")?.header;
        let status = |status| u16::try_from(status).map_err(|_| "HTTP status is outside the integer range".to_owned());
        if matches!(ordinal, 8 | 21) {
            let task = context.create_pending_task_for_call().map_err(|error| format!("{error:?}"))?;
            context.settle_created_task(task, Err(host_http_error(
                "live response end callbacks require a Node embedding host".to_owned(),
            ))).map_err(|error| format!("{error:?}"))?;
            return Ok(RuntimeValue::Task(task));
        }
        if ordinal == 11 {
            let [_, file] = arguments else {
                return Err("live HTTP file transfer expects a response description".to_owned());
            };
            let file = runtime_http_response(file.clone(), self.http_abi.ok_or("HTTP host ABI is not linked")?)?;
            let task = context.create_pending_task_for_call().map_err(|error| format!("{error:?}"))?;
            let dispatcher = dispatcher.clone();
            let submitted = self.services.as_mut().ok_or("HTTP services are not linked".to_owned())
                .and_then(|services| services.submit_http_file(dispatcher, token, owner, file, task));
            return settle_host_task_submission(context, task, submitted);
        }
        if ordinal == 22 {
            if arguments.len() != 1 {
                return Err("live response drain expects one response handle".to_owned());
            }
            let task = context.create_pending_task_for_call().map_err(|error| format!("{error:?}"))?;
            let drain = dispatcher.live_response(token, owner, |response, _| response.drain_handle());
            match drain {
                Ok(Some(drain)) => {
                    let submitted = self.services.as_mut().ok_or("HTTP services are not linked")?
                        .submit_http_drain(drain, task);
                    return settle_host_task_submission(context, task, submitted);
                }
                outcome => {
                    context.settle_created_task(task, outcome.map(|_| RuntimeValue::Null).map_err(host_http_error))
                        .map_err(|error| format!("{error:?}"))?;
                    return Ok(RuntimeValue::Task(task));
                }
            }
        }
        let accepted = match (ordinal, &arguments[1..]) {
            (5, [RuntimeValue::Integer(code), RuntimeValue::Array(headers)]) => {
                let headers = runtime_http_headers(headers, header_type)?;
                let status = status(*code)?;
                dispatcher.live_response(token, owner, |response, head| response.write_head(status, &headers, head))?
            }
            (6, [RuntimeValue::Bytes(body)]) => {
                dispatcher.live_response(token, owner, |response, head| response.write(body.clone(), head))?
            }
            (7, [RuntimeValue::Bytes(body)]) => {
                dispatcher.live_response(token, owner, |response, head| response.end(body.clone(), head))?
            }
            (9, []) => dispatcher.live_response(token, owner, |response, _| response.headers_sent())?,
            (10, []) => {
                dispatcher.live_response(token, owner, |response, _| {
                    let state = std::mem::replace(response, crate::http_live_response::LiveResponse::Finished);
                    state.abort("live HTTP response was destroyed".to_owned());
                })?;
                return Ok(RuntimeValue::Null);
            }
            (12, [RuntimeValue::Integer(code), RuntimeValue::Array(headers), RuntimeValue::Bytes(body)]) => {
                let headers = runtime_http_headers(headers, header_type)?;
                let status = status(*code)?;
                dispatcher.live_response(token, owner, |response, head| response.send(status, &headers, body.clone(), head))?
            }
            // Standalone listeners have no downstream Node middleware.
            (23, [])
            | (24, [RuntimeValue::Integer(_), RuntimeValue::Array(_)])
            | (25, [RuntimeValue::Integer(_), RuntimeValue::Array(_), RuntimeValue::Integer(_), RuntimeValue::String(_)]) => {
                if let Some(RuntimeValue::Array(headers)) = arguments.get(2) {
                    runtime_http_headers(headers, header_type)?;
                }
                false
            }
            _ => return Err("invalid live HTTP response operation".to_owned()),
        };
        Ok(RuntimeValue::Boolean(accepted))
    }

    fn listen_http(
        &mut self,
        address: SocketAddr,
        limit: usize,
        handler: &RuntimeValue,
        live: bool,
        context: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String> {
        let task = context.create_pending_task_for_call().map_err(|error| format!("{error:?}"))?;
        let outcome = (|| {
            let listener = std::net::TcpListener::bind(address)
                .map_err(|error| format!("could not bind HTTP listener at {address}: {error}"))?;
            listener.set_nonblocking(true).map_err(|error| error.to_string())?;
            let bound = listener.local_addr().map_err(|error| error.to_string())?;
            let token = i64::try_from(self.http_listeners.len()).map_err(|_| "HTTP listener ID space exhausted")?;
            let handle = context.external_struct_value(&http_type_key("ServerHandle"),
                &[("token".to_owned(), RuntimeValue::Integer(token))])
                .map_err(|error| format!("{error:?}"))?;
            let dispatcher = self.http_dispatcher.clone().ok_or("HTTP dispatcher is not linked")?
                .with_live_responses(live);
            let services = self.services.as_mut().ok_or("HTTP services are not linked")?;
            let callback = context.retain_callback(handler).map_err(|error| format!("{error:?}"))?;
            let control = Arc::new(crate::http_listener::HttpListener::new(bound));
            if let Err(error) = services.submit_http_listener(listener, limit, callback, dispatcher, Arc::clone(&control)) {
                context.release_callback(callback).map_err(|error| format!("{error:?}"))?;
                return Err(error);
            }
            self.http_listeners.push(control);
            Ok(handle)
        })();
        context.settle_created_task(task, outcome.map_err(host_http_error))
            .map_err(|error| format!("{error:?}"))?;
        Ok(RuntimeValue::Task(task))
    }

    fn call_http_listener(
        &mut self,
        ordinal: usize,
        arguments: &[RuntimeValue],
        context: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String> {
        let Some(RuntimeValue::Struct { declaration, fields, .. }) = arguments.first() else {
            return Err("HTTP listener operation expects a ServerHandle".to_owned());
        };
        if context.external_nominal_declaration(&http_type_key("ServerHandle")) != Some(*declaration) {
            return Err("HTTP listener handle has the wrong nominal type".to_owned());
        }
        let token = runtime_integer_field(fields, "token")?;
        let listener = usize::try_from(token).ok().and_then(|slot| self.http_listeners.get(slot))
            .ok_or_else(|| "unknown HTTP listener".to_owned())?;
        match (ordinal, &arguments[1..]) {
            (15, []) => {
                let Some(address) = listener.address() else { return Ok(RuntimeValue::Null) };
                let family = if address.is_ipv4() { "IPv4" } else { "IPv6" };
                context.external_struct_value(&http_type_key("ServerAddress"), &[
                    ("address".to_owned(), RuntimeValue::String(Arc::from(address.ip().to_string()))),
                    ("family".to_owned(), RuntimeValue::String(Arc::from(family))),
                    ("port".to_owned(), RuntimeValue::Integer(i64::from(address.port()))),
                ]).map_err(|error| format!("{error:?}"))
            }
            (16, [RuntimeValue::Integer(milliseconds)]) if *milliseconds >= -1 => {
                let timeout = u64::try_from(*milliseconds).ok().map(Duration::from_millis);
                let task = context.create_pending_task_for_call().map_err(|error| format!("{error:?}"))?;
                match listener.close(timeout) {
                    Ok(()) => settle_listener_observer(listener, task, context)?,
                    Err(error) => context.settle_created_task(task, Err(host_http_error(error)))
                        .map_err(|error| format!("{error:?}"))?,
                }
                Ok(RuntimeValue::Task(task))
            }
            (17, []) => {
                let task = context.create_pending_task_for_call().map_err(|error| format!("{error:?}"))?;
                settle_listener_observer(listener, task, context)?;
                Ok(RuntimeValue::Task(task))
            }
            (26, [RuntimeValue::Integer(target)]) => {
                Ok(RuntimeValue::Boolean(listener.disconnect(*target)))
            }
            (27, []) => {
                let task = context.create_pending_task_for_call().map_err(|error| format!("{error:?}"))?;
                let submitted = self.services.as_mut().ok_or("HTTP services are not linked".to_owned())
                    .and_then(|services| services.submit_http_event(listener, task));
                settle_host_task_submission(context, task, submitted)
            }
            (28, [RuntimeValue::Integer(id), RuntimeValue::Integer(key), RuntimeValue::Integer(value)]) => {
                listener.socket_control(*id, *key, *value).map(RuntimeValue::Integer)
            }
            (29, [RuntimeValue::Integer(key), RuntimeValue::Integer(milliseconds)]) => {
                listener.configure_timeout(*key, *milliseconds).map(RuntimeValue::Boolean)
            }
            (30, [RuntimeValue::Integer(id)]) => listener.socket_read(*id).map(RuntimeValue::Bytes),
            (31, [RuntimeValue::Integer(id), RuntimeValue::Bytes(bytes), RuntimeValue::Boolean(finish)]) => {
                listener.socket_write(*id, bytes.clone(), *finish).map(RuntimeValue::Boolean)
            }
            _ => Err("invalid HTTP listener operation".to_owned()),
        }
    }

    fn call_http_router(
        &self,
        function: HostFunctionId,
        arguments: &[RuntimeValue],
        tasks: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String> {
        let declaration = self
            .http_route_index
            .ok_or_else(|| "HTTP router host ABI is not linked".to_owned())?;
        match function.ordinal() {
            0 => {
                let [RuntimeValue::Array(methods), RuntimeValue::Array(patterns)] = arguments
                else {
                    return Err(
                        "intrinsic.httpRouter.compileRoutes expects two string arrays".to_owned(),
                    );
                };
                if methods.len() != patterns.len() {
                    return Err("HTTP router method and pattern counts differ".to_owned());
                }
                let mut routes = Vec::with_capacity(methods.len());
                for (method, pattern) in methods.iter().zip(patterns.iter()) {
                    let (RuntimeValue::String(method), RuntimeValue::String(pattern)) =
                        (method, pattern)
                    else {
                        return Err("HTTP router methods and patterns must be strings".to_owned());
                    };
                    routes.push(HttpRoutePattern {
                        method: method.to_string(),
                        pattern: pattern.to_string(),
                    });
                }
                tasks
                    .http_route_index_value(
                        &http_router_type_key("RouteIndex"),
                        HttpRouteIndex::new(&routes),
                    )
                    .map_err(|error| format!("could not create HTTP route index: {:?}", error.kind))
            }
            1 | 2 => {
                let [
                    RuntimeValue::HttpRouteIndex(index),
                    RuntimeValue::String(method),
                    RuntimeValue::String(path),
                ] = arguments
                else {
                    return Err(
                        "intrinsic.httpRouter lookup expects a route index, method, and path"
                            .to_owned(),
                    );
                };
                if index.declaration() != declaration || !tasks.owns_http_route_index(index) {
                    return Err("HTTP route index has the wrong nominal type".to_owned());
                }
                let result = index
                    .resolve(method, path)
                    .ok_or_else(|| "HTTP route index exceeds the VJ integer range".to_owned())?;
                Ok(RuntimeValue::Integer(
                    if function.ordinal() == 1 && result == -2 {
                        -1
                    } else {
                        result
                    },
                ))
            }
            _ => Err("intrinsic.httpRouter function identity is invalid".to_owned()),
        }
    }

    fn call_http_rate_limit_consume(
        &mut self,
        arguments: &[RuntimeValue],
    ) -> Result<RuntimeValue, String> {
        let abi = self
            .http_abi
            .ok_or_else(|| "HTTP host ABI is not linked".to_owned())?;
        let [
            RuntimeValue::String(scope),
            RuntimeValue::String(remote_address),
            RuntimeValue::Integer(window_ms),
            RuntimeValue::Integer(max_requests),
        ] = arguments
        else {
            return Err(
                "intrinsic.http.rateLimitConsume expects scope, address, window, and limit"
                    .to_owned(),
            );
        };
        let window_ms = u64::try_from(*window_ms)
            .ok()
            .filter(|value| *value > 0)
            .ok_or_else(|| "rate limit window must be positive".to_owned())?;
        let max_requests = u64::try_from(*max_requests)
            .ok()
            .filter(|value| *value > 0)
            .ok_or_else(|| "rate limit maximum must be positive".to_owned())?;
        if scope.is_empty() || scope.len() > 128 {
            return Err("rate limit scope must contain 1 to 128 bytes".to_owned());
        }
        if remote_address.is_empty() || remote_address.len() > 256 {
            return Err("rate limit address must contain 1 to 256 bytes".to_owned());
        }

        let consume = |table: &mut crate::http_rate_limit::RateLimitTable| {
            let now_ms = process_monotonic_milliseconds().min(i64::MAX as u128) as u64;
            table.consume(scope, remote_address, now_ms, window_ms, max_requests)
        };
        let decision = if let Some(worker) = &self.http_worker {
            let mut table = worker
                .rate_limits
                .lock()
                .map_err(|_| "shared HTTP rate limit owner failed")?;
            consume(&mut table)
        } else {
            consume(&mut self.rate_limiter)
        };
        Ok(RuntimeValue::Struct {
            declaration: abi.rate_limit_decision,
            type_arguments: Arc::from([]),
            fields: Arc::from(vec![
                (
                    "allowed".to_owned(),
                    RuntimeValue::Boolean(decision.allowed),
                ),
                (
                    "remaining".to_owned(),
                    RuntimeValue::Integer(decision.remaining),
                ),
                (
                    "retryAfterMilliseconds".to_owned(),
                    RuntimeValue::Integer(decision.retry_after_ms),
                ),
            ]),
        })
    }
}

fn host_http_error(message: String) -> RuntimeError {
    RuntimeError::global(RuntimeErrorKind::HostFailure(message))
}

fn settle_listener_observer(
    listener: &crate::http_listener::HttpListener,
    task: crate::execution::TaskId,
    context: &mut HostCallContext<'_>,
) -> Result<(), String> {
    if let Some(outcome) = listener.observe(task) {
        let result = outcome.and_then(|value| context.materialize_created_task_result(task, &value)
            .ok_or_else(|| "HTTP shutdown result does not match its task type".to_owned()));
        context.settle_created_task(task, result.map_err(host_http_error))
            .map_err(|error| format!("{error:?}"))?;
    }
    Ok(())
}

fn validate_environment_name(name: &str) -> Result<(), String> {
    if name.is_empty() || name.contains('=') || name.contains('\0') {
        return Err("environment name must be nonempty and cannot contain '=' or NUL".to_owned());
    }
    Ok(())
}

fn settle_host_task_submission(
    tasks: &mut HostCallContext<'_>,
    task: crate::execution::TaskId,
    submitted: Result<(), String>,
) -> Result<RuntimeValue, String> {
    if let Err(message) = submitted {
        tasks
            .settle_created_task(
                task,
                Err(host_http_error(message)),
            )
            .map_err(|error| {
                format!("could not settle rejected host operation: {:?}", error.kind)
            })?;
    }
    Ok(RuntimeValue::Task(task))
}

fn database_token(value: &RuntimeValue, abi: DatabaseAbi) -> Result<i64, String> {
    let RuntimeValue::Struct {
        declaration,
        fields,
        ..
    } = value
    else {
        return Err("database capability has the wrong runtime value".to_owned());
    };
    if *declaration != abi.database {
        return Err("database capability has the wrong nominal type".to_owned());
    }
    runtime_integer_field(fields, "token")
}

fn transaction_token(value: &RuntimeValue, abi: DatabaseAbi) -> Result<i64, String> {
    let RuntimeValue::Struct {
        declaration,
        fields,
        type_arguments,
    } = value
    else {
        return Err("database transaction capability has the wrong runtime value".to_owned());
    };
    if *declaration != abi.transaction || !type_arguments.is_empty() {
        return Err("database transaction capability has the wrong nominal type".to_owned());
    }
    runtime_integer_field(fields, "token")
}

fn runtime_database_parameter(value: &RuntimeValue, abi: DatabaseAbi) -> Result<HostValue, String> {
    let RuntimeValue::Enum {
        declaration,
        variant,
        payload,
    } = value
    else {
        return Err("SQLite parameters must use std.db.SqlValue variants".to_owned());
    };
    if *declaration != abi.sql_value {
        return Err("SQLite parameter has the wrong nominal enum type".to_owned());
    }
    let (name, payload) = match (*variant, payload.as_ref()) {
        (0, []) => ("Null", Vec::new()),
        (1, [RuntimeValue::Boolean(value)]) => ("Bool", vec![HostValue::Boolean(*value)]),
        (2, [RuntimeValue::Integer(value)]) => ("Integer", vec![HostValue::Integer(*value)]),
        (3, [RuntimeValue::Float(value)]) => ("Float", vec![HostValue::Float(*value)]),
        (4, [RuntimeValue::String(value)]) => ("String", vec![HostValue::String(value.clone())]),
        _ => return Err("SQLite parameter has an invalid std.db.SqlValue payload".to_owned()),
    };
    Ok(HostValue::Enum {
        nominal: database_type_key("SqlValue"),
        variant: name.to_owned(),
        payload,
    })
}

fn runtime_string_field(fields: &[(String, RuntimeValue)], name: &str) -> Result<String, String> {
    match runtime_struct_field(fields, name)? {
        RuntimeValue::String(value) => Ok(value.to_string()),
        _ => Err(format!("HTTP configuration field '{name}' must be string")),
    }
}

fn runtime_integer_field(fields: &[(String, RuntimeValue)], name: &str) -> Result<i64, String> {
    match runtime_struct_field(fields, name)? {
        RuntimeValue::Integer(value) => Ok(*value),
        _ => Err(format!("HTTP configuration field '{name}' must be int")),
    }
}

fn runtime_struct_field<'a>(
    fields: &'a [(String, RuntimeValue)],
    name: &str,
) -> Result<&'a RuntimeValue, String> {
    let mut matches = fields.iter().filter(|(key, _)| key == name);
    let value = matches
        .next()
        .map(|(_, value)| value)
        .ok_or_else(|| format!("HTTP struct is missing field '{name}'"))?;
    if matches.next().is_some() {
        return Err(format!("HTTP struct duplicates field '{name}'"));
    }
    Ok(value)
}

fn validate_nominal_bindings(module: &HostModuleSpec, types: &TypeStore) -> Result<(), String> {
    fn validate(ty: &ExternalType, types: &TypeStore) -> Result<(), String> {
        match ty {
            ExternalType::Builtin(_) => Ok(()),
            ExternalType::Nominal(key) => types
                .external_nominal_declaration(key)
                .map(|_| ())
                .ok_or_else(|| {
                    format!(
                        "host ABI nominal type '{}.{}' is not linked to this program",
                        key.module, key.name
                    )
                }),
            ExternalType::Array(element)
            | ExternalType::Optional(element)
            | ExternalType::Task(element) => validate(element, types),
            ExternalType::Function(parameters, result) => {
                for parameter in parameters {
                    validate(parameter, types)?;
                }
                validate(result, types)
            }
        }
    }

    for function in &module.functions {
        for parameter in &function.signature.parameters {
            validate(parameter, types)?;
        }
        validate(&function.signature.result, types)?;
    }
    for nominal in &module.nominal_types {
        if types.external_nominal_declaration(nominal).is_none() {
            return Err(format!(
                "host ABI nominal type '{}.{}' is not linked to this program",
                nominal.module, nominal.name
            ));
        }
    }
    Ok(())
}

fn validate_json_value_layout(
    types: &TypeStore,
) -> Result<
    (
        crate::semantic::DeclarationId,
        crate::semantic::DeclarationId,
    ),
    String,
> {
    let value_key = json_value_key();
    let field_key = json_field_key();
    let value_declaration = types
        .external_nominal_declaration(&value_key)
        .ok_or_else(|| "JSON host ABI is missing std.jsonValue.JsonValue".to_owned())?;
    let field_declaration = types
        .external_nominal_declaration(&field_key)
        .ok_or_else(|| "JSON host ABI is missing std.jsonValue.JsonField".to_owned())?;
    let Some(ExternalNominalLayout::Enum(variants)) = types.external_nominal_layout(&value_key)
    else {
        return Err("std.jsonValue.JsonValue must be an enum".to_owned());
    };
    let names = [
        "Null", "Bool", "Integer", "Float", "String", "Array", "Object",
    ];
    if variants.len() != names.len()
        || variants
            .iter()
            .zip(names)
            .any(|(variant, expected)| variant.name != expected)
    {
        return Err("std.jsonValue.JsonValue variants do not match the JSON host ABI".to_owned());
    }
    for (index, builtin) in [
        None,
        Some(BuiltinType::Bool),
        Some(BuiltinType::Int),
        Some(BuiltinType::Float),
        Some(BuiltinType::String),
    ]
    .into_iter()
    .enumerate()
    {
        let payload = &variants[index].payload;
        if builtin.is_none() {
            if !payload.is_empty() {
                return Err("JsonValue.Null must not have a payload".to_owned());
            }
        } else if payload.len() != 1
            || !matches!(types.get(payload[0]), Ok(TypeKind::Builtin(found)) if Some(*found) == builtin)
        {
            return Err(format!(
                "JsonValue.{} payload does not match the JSON host ABI",
                names[index]
            ));
        }
    }
    let recursive_array = |type_id: crate::types::TypeId| matches!(types.get(type_id), Ok(TypeKind::Array(element)) if matches!(types.get(*element), Ok(TypeKind::Nominal { declaration, arguments }) if *declaration == value_declaration && arguments.is_empty()));
    if variants[5].payload.len() != 1 || !recursive_array(variants[5].payload[0]) {
        return Err("JsonValue.Array must contain [JsonValue]".to_owned());
    }
    let fields = match types.external_nominal_layout(&field_key) {
        Some(ExternalNominalLayout::Struct(fields)) => fields,
        _ => return Err("std.jsonValue.JsonField must be a struct".to_owned()),
    };
    if variants[6].payload.len() != 1
        || !matches!(types.get(variants[6].payload[0]), Ok(TypeKind::Array(element)) if matches!(types.get(*element), Ok(TypeKind::Nominal { declaration, arguments }) if *declaration == field_declaration && arguments.is_empty()))
    {
        return Err("JsonValue.Object must contain [JsonField]".to_owned());
    }
    if fields.len() != 2
        || fields[0].name != "key"
        || !matches!(
            types.get(fields[0].ty),
            Ok(TypeKind::Builtin(BuiltinType::String))
        )
        || fields[1].name != "value"
        || !matches!(types.get(fields[1].ty), Ok(TypeKind::Nominal { declaration, arguments }) if *declaration == value_declaration && arguments.is_empty())
    {
        return Err("JsonField fields do not match the JSON host ABI".to_owned());
    }
    Ok((value_declaration, field_declaration))
}

fn validate_http_layout(types: &TypeStore) -> Result<HttpAbi, String> {
    use crate::types::TypeKind;

    let config_key = http_type_key("ServerConfig");
    let header_key = http_type_key("Header");
    let request_key = http_type_key("Request");
    let response_key = http_type_key("Response");
    let rate_limit_decision_key = http_type_key("RateLimitDecision");
    let config = types
        .external_nominal_declaration(&config_key)
        .ok_or_else(|| "std.http.ServerConfig is not linked".to_owned())?;
    let header = types
        .external_nominal_declaration(&header_key)
        .ok_or_else(|| "std.http.Header is not linked".to_owned())?;
    let _request = types
        .external_nominal_declaration(&request_key)
        .ok_or_else(|| "std.http.Request is not linked".to_owned())?;
    let response = types
        .external_nominal_declaration(&response_key)
        .ok_or_else(|| "std.http.Response is not linked".to_owned())?;
    let rate_limit_decision = types
        .external_nominal_declaration(&rate_limit_decision_key)
        .ok_or_else(|| "std.http.RateLimitDecision is not linked".to_owned())?;

    fn fields<'a>(
        types: &'a TypeStore,
        key: &ExternalNominalType,
    ) -> Result<&'a [crate::types::ExternalStructFieldLayout], String> {
        match types.external_nominal_layout(key) {
            Some(ExternalNominalLayout::Struct(fields)) => Ok(fields),
            _ => Err(format!(
                "{}.{} must have a struct layout",
                key.module, key.name
            )),
        }
    }
    fn field<'a>(
        fields: &'a [crate::types::ExternalStructFieldLayout],
        name: &str,
    ) -> Result<&'a crate::types::ExternalStructFieldLayout, String> {
        let mut found = fields.iter().filter(|field| field.name == name);
        let field = found
            .next()
            .ok_or_else(|| format!("HTTP ABI is missing field '{name}'"))?;
        if found.next().is_some() {
            return Err(format!("HTTP ABI duplicates field '{name}'"));
        }
        Ok(field)
    }
    fn string_field(
        types: &TypeStore,
        fields: &[crate::types::ExternalStructFieldLayout],
        name: &str,
    ) -> Result<(), String> {
        if matches!(
            types.get(field(fields, name)?.ty),
            Ok(TypeKind::Builtin(BuiltinType::String))
        ) {
            Ok(())
        } else {
            Err(format!("HTTP ABI field '{name}' must be string"))
        }
    }
    fn int_field(
        types: &TypeStore,
        fields: &[crate::types::ExternalStructFieldLayout],
        name: &str,
    ) -> Result<(), String> {
        if matches!(
            types.get(field(fields, name)?.ty),
            Ok(TypeKind::Builtin(BuiltinType::Int))
        ) {
            Ok(())
        } else {
            Err(format!("HTTP ABI field '{name}' must be int"))
        }
    }
    fn bool_field(
        types: &TypeStore,
        fields: &[crate::types::ExternalStructFieldLayout],
        name: &str,
    ) -> Result<(), String> {
        if matches!(
            types.get(field(fields, name)?.ty),
            Ok(TypeKind::Builtin(BuiltinType::Bool))
        ) {
            Ok(())
        } else {
            Err(format!("HTTP ABI field '{name}' must be bool"))
        }
    }
    fn headers_field(
        types: &TypeStore,
        fields: &[crate::types::ExternalStructFieldLayout],
        header: crate::semantic::DeclarationId,
    ) -> Result<(), String> {
        if matches!(types.get(field(fields, "headers")?.ty), Ok(TypeKind::Array(element)) if matches!(types.get(*element), Ok(TypeKind::Nominal { declaration, arguments }) if *declaration == header && arguments.is_empty()))
        {
            Ok(())
        } else {
            Err("HTTP ABI field 'headers' must be [Header]".to_owned())
        }
    }

    let config_fields = fields(types, &config_key)?;
    match config_fields.len() {
        3 => {}
        5 => {
            int_field(types, config_fields, "keepAliveTimeout")?;
            int_field(types, config_fields, "keepAliveTimeoutBuffer")?;
        }
        _ => return Err("ServerConfig layout does not match the HTTP host ABI".to_owned()),
    }
    string_field(types, config_fields, "host")?;
    int_field(types, config_fields, "port")?;
    int_field(types, config_fields, "maxRequestBodyBytes")?;
    let header_fields = fields(types, &header_key)?;
    if header_fields.len() != 2 {
        return Err("Header must contain exactly name and value".to_owned());
    }
    string_field(types, header_fields, "name")?;
    string_field(types, header_fields, "value")?;
    let request_fields = fields(types, &request_key)?;
    let request_capabilities = match request_fields.len() {
        16 => false,
        18 => {
            int_field(types, request_fields, "bodyStreamToken")?;
            let node_key = ExternalNominalType { module: "std.nodeTypesTypes".to_owned(), name: "Value".to_owned() };
            let node = types.external_nominal_declaration(&node_key)
                .ok_or_else(|| "std.nodeTypesTypes.Value is not linked".to_owned())?;
            if !matches!(types.get(field(request_fields, "nodeRequest")?.ty),
                Ok(TypeKind::Optional(inner)) if matches!(types.get(*inner),
                    Ok(TypeKind::Nominal { declaration, arguments }) if *declaration == node && arguments.is_empty()))
            {
                return Err("HTTP ABI field 'nodeRequest' must be an optional Node Value".to_owned());
            }
            true
        }
        _ => return Err("Request layout does not match the HTTP host ABI".to_owned()),
    };
    string_field(types, request_fields, "method")?;
    string_field(types, request_fields, "path")?;
    string_field(types, request_fields, "query")?;
    headers_field(types, request_fields, header)?;
    string_field(types, request_fields, "body")?;
    if !matches!(
        types.get(field(request_fields, "bodyBytes")?.ty),
        Ok(TypeKind::Builtin(BuiltinType::Bytes))
    ) {
        return Err("HTTP ABI field 'bodyBytes' must be Bytes".to_owned());
    }
    string_field(types, request_fields, "url")?;
    string_field(types, request_fields, "httpVersion")?;
    for name in ["httpVersionMajor", "httpVersionMinor"] {
        int_field(types, request_fields, name)?;
    }
    for name in ["rawHeaders", "rawTrailers"] {
        if !matches!(types.get(field(request_fields, name)?.ty), Ok(TypeKind::Array(element)) if matches!(types.get(*element), Ok(TypeKind::Builtin(BuiltinType::String))))
        {
            return Err(format!("HTTP ABI field '{name}' must be [string]"));
        }
    }
    let multipart_key = http_type_key("MultipartPart");
    let multipart_declaration = types
        .external_nominal_declaration(&multipart_key)
        .ok_or_else(|| "std.http.MultipartPart is not linked".to_owned())?;
    let multipart_fields = fields(types, &multipart_key)?;
    if multipart_fields.len() != 5
        || multipart_fields[0].name != "fieldName"
        || !matches!(
            types.get(multipart_fields[0].ty),
            Ok(TypeKind::Builtin(BuiltinType::String))
        )
        || multipart_fields[1].name != "fileName"
        || !matches!(types.get(multipart_fields[1].ty), Ok(TypeKind::Optional(inner)) if matches!(types.get(*inner), Ok(TypeKind::Builtin(BuiltinType::String))))
        || multipart_fields[2].name != "contentType"
        || !matches!(types.get(multipart_fields[2].ty), Ok(TypeKind::Optional(inner)) if matches!(types.get(*inner), Ok(TypeKind::Builtin(BuiltinType::String))))
        || multipart_fields[3].name != "text"
        || !matches!(types.get(multipart_fields[3].ty), Ok(TypeKind::Optional(inner)) if matches!(types.get(*inner), Ok(TypeKind::Builtin(BuiltinType::String))))
        || multipart_fields[4].name != "bytes"
        || !matches!(
            types.get(multipart_fields[4].ty),
            Ok(TypeKind::Builtin(BuiltinType::Bytes))
        )
    {
        return Err("MultipartPart fields do not match the HTTP host ABI".to_owned());
    }
    if !matches!(types.get(field(request_fields, "multipartParts")?.ty), Ok(TypeKind::Array(element)) if matches!(types.get(*element), Ok(TypeKind::Nominal { declaration, arguments }) if *declaration == multipart_declaration && arguments.is_empty()))
    {
        return Err("HTTP ABI field 'multipartParts' must be [MultipartPart]".to_owned());
    }
    if !matches!(types.get(field(request_fields, "multipartError")?.ty), Ok(TypeKind::Optional(inner)) if matches!(types.get(*inner), Ok(TypeKind::Builtin(BuiltinType::String))))
    {
        return Err("HTTP ABI field 'multipartError' must be string?".to_owned());
    }
    string_field(types, request_fields, "remoteAddress")?;
    if !matches!(
        types.get(field(request_fields, "isSecure")?.ty),
        Ok(TypeKind::Builtin(BuiltinType::Bool))
    ) {
        return Err("HTTP ABI field 'isSecure' must be bool".to_owned());
    }
    let response_fields = fields(types, &response_key)?;
    if response_fields.len() != 6 {
        return Err("Response layout does not match the HTTP host ABI".to_owned());
    }
    int_field(types, response_fields, "status")?;
    headers_field(types, response_fields, header)?;
    string_field(types, response_fields, "body")?;
    if !matches!(types.get(field(response_fields, "bodyBytes")?.ty), Ok(TypeKind::Optional(inner)) if matches!(types.get(*inner), Ok(TypeKind::Builtin(BuiltinType::Bytes))))
    {
        return Err("HTTP ABI field 'bodyBytes' must be Bytes?".to_owned());
    }
    string_field(types, response_fields, "filePath")?;
    bool_field(types, response_fields, "removeFileAfterOpen")?;
    let decision_fields = fields(types, &rate_limit_decision_key)?;
    if decision_fields.len() != 3 {
        return Err(
            "RateLimitDecision must contain exactly allowed, remaining, and retryAfterMilliseconds"
                .to_owned(),
        );
    }
    bool_field(types, decision_fields, "allowed")?;
    int_field(types, decision_fields, "remaining")?;
    int_field(types, decision_fields, "retryAfterMilliseconds")?;
    Ok(HttpAbi {
        request_capabilities,
        config,
        header,
        response,
        rate_limit_decision,
    })
}

fn validate_http_route_index_layout(
    types: &TypeStore,
) -> Result<crate::semantic::DeclarationId, String> {
    let key = http_router_type_key("RouteIndex");
    let declaration = types
        .external_nominal_declaration(&key)
        .ok_or_else(|| "std.httpRouterTypes.RouteIndex is not linked".to_owned())?;
    let fields = match types.external_nominal_layout(&key) {
        Some(ExternalNominalLayout::Struct(fields)) => fields,
        _ => return Err("std.httpRouterTypes.RouteIndex must have a struct layout".to_owned()),
    };
    if fields.len() != 1
        || fields[0].name != "routeCount"
        || !matches!(
            types.get(fields[0].ty),
            Ok(TypeKind::Builtin(BuiltinType::Int))
        )
    {
        return Err("std.httpRouterTypes.RouteIndex must contain only routeCount: int".to_owned());
    }
    Ok(declaration)
}

fn validate_database_layout(types: &TypeStore) -> Result<DatabaseAbi, String> {
    let key = database_type_key("Database");
    let declaration = types
        .external_nominal_declaration(&key)
        .ok_or_else(|| "std.db.Database is not linked".to_owned())?;
    let Some(ExternalNominalLayout::Struct(fields)) = types.external_nominal_layout(&key) else {
        return Err("std.db.Database must have a struct layout".to_owned());
    };
    if fields.len() != 1
        || fields[0].name != "token"
        || !matches!(
            types.get(fields[0].ty),
            Ok(TypeKind::Builtin(BuiltinType::Int))
        )
    {
        return Err("std.db.Database must contain exactly one int token field".to_owned());
    }
    let transaction_key = database_type_key("Transaction");
    let transaction = types
        .external_nominal_declaration(&transaction_key)
        .ok_or_else(|| "std.db.Transaction is not linked".to_owned())?;
    let Some(ExternalNominalLayout::Struct(fields)) =
        types.external_nominal_layout(&transaction_key)
    else {
        return Err("std.db.Transaction must have a struct layout".to_owned());
    };
    if fields.len() != 1
        || fields[0].name != "token"
        || !matches!(
            types.get(fields[0].ty),
            Ok(TypeKind::Builtin(BuiltinType::Int))
        )
    {
        return Err("std.db.Transaction must contain exactly one int token field".to_owned());
    }
    let value_key = database_type_key("SqlValue");
    let sql_value = types
        .external_nominal_declaration(&value_key)
        .ok_or_else(|| "std.db.SqlValue is not linked".to_owned())?;
    let Some(ExternalNominalLayout::Enum(variants)) = types.external_nominal_layout(&value_key)
    else {
        return Err("std.db.SqlValue must have an enum layout".to_owned());
    };
    let expected = [
        ("Null", None),
        ("Bool", Some(BuiltinType::Bool)),
        ("Integer", Some(BuiltinType::Int)),
        ("Float", Some(BuiltinType::Float)),
        ("String", Some(BuiltinType::String)),
    ];
    if variants.len() != expected.len() || variants.iter().zip(expected).any(|(variant, (name, payload))| {
        variant.name != name || match payload {
            None => !variant.payload.is_empty(),
            Some(expected) => variant.payload.len() != 1 || !matches!(types.get(variant.payload[0]), Ok(TypeKind::Builtin(actual)) if *actual == expected),
        }
    }) {
        return Err("std.db.SqlValue variants do not match the database ABI".to_owned());
    }
    Ok(DatabaseAbi {
        database: declaration,
        transaction,
        sql_value,
    })
}

fn runtime_http_response(value: RuntimeValue, abi: HttpAbi) -> Result<HttpResponse, String> {
    let RuntimeValue::Struct {
        declaration,
        fields,
        ..
    } = value
    else {
        return Err("HTTP handler must return std.http.Response".to_owned());
    };
    if declaration != abi.response {
        return Err("HTTP handler returned a different nominal struct".to_owned());
    }
    fn field<'a>(
        fields: &'a [(String, RuntimeValue)],
        name: &str,
    ) -> Result<&'a RuntimeValue, String> {
        let mut matches = fields.iter().filter(|(key, _)| key == name);
        let value = matches
            .next()
            .map(|(_, value)| value)
            .ok_or_else(|| format!("HTTP response is missing field '{name}'"))?;
        if matches.next().is_some() {
            return Err(format!("HTTP response duplicates field '{name}'"));
        }
        Ok(value)
    }
    let status = match field(&fields, "status")? {
        RuntimeValue::Integer(status) => {
            let status = u16::try_from(*status)
                .map_err(|_| "HTTP status must be in the range 200..599".to_owned())?;
            if !(200..=599).contains(&status) {
                return Err("HTTP final response status must be in the range 200..599".to_owned());
            }
            status
        }
        _ => return Err("HTTP response status must be int".to_owned()),
    };
    let body = match field(&fields, "body")? {
        RuntimeValue::String(body) => body.to_string(),
        _ => return Err("HTTP response body must be string".to_owned()),
    };
    let file_path = match field(&fields, "filePath")? {
        RuntimeValue::String(path) => path.to_string(),
        _ => return Err("HTTP response filePath must be string".to_owned()),
    };
    let remove_file_after_open = match field(&fields, "removeFileAfterOpen")? {
        RuntimeValue::Boolean(remove) => *remove,
        _ => return Err("HTTP response removeFileAfterOpen must be bool".to_owned()),
    };
    let headers = match field(&fields, "headers")? {
        RuntimeValue::Array(headers) => headers,
        _ => return Err("HTTP response headers must be [Header]".to_owned()),
    };
    let headers = runtime_http_headers(headers, abi.header)?;
    Ok(HttpResponse {
        status,
        headers,
        body,
        file_path,
        remove_file_after_open,
    })
}

fn runtime_http_headers(
    headers: &[RuntimeValue],
    nominal: crate::semantic::DeclarationId,
) -> Result<Vec<(String, String)>, String> {
    headers.iter().map(|header| {
        let RuntimeValue::Struct { declaration, fields, .. } = header else {
            return Err("HTTP response headers contain a non-Header value".to_owned());
        };
        if *declaration != nominal {
            return Err("HTTP response header has the wrong nominal type".to_owned());
        }
        Ok((runtime_string_field(fields, "name")?, runtime_string_field(fields, "value")?))
    }).collect()
}

fn io_module() -> HostModuleSpec {
    HostModuleSpec {
        key: module_key(IO_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: ["writeStdout", "writeStderr"]
            .into_iter()
            .map(|name| function(name, vec![builtin(BuiltinType::String)], builtin(BuiltinType::Void)))
            .collect(),
    }
}

fn task_module() -> HostModuleSpec {
    HostModuleSpec {
        key: module_key(TASK_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![
            function("closeTask", vec![builtin(BuiltinType::Any)], builtin(BuiltinType::Bool)),
            function("isReady", vec![builtin(BuiltinType::Any)], builtin(BuiltinType::Bool)),
            function("nextTick", vec![builtin(BuiltinType::Any)], builtin(BuiltinType::Bool)),
            function("externalCallback", vec![builtin(BuiltinType::Any)], builtin(BuiltinType::Bool)),
            function("nextTickAndWait", vec![builtin(BuiltinType::Any)], ExternalType::Task(Box::new(builtin(BuiltinType::Void)))),
        ],
    }
}

fn gc_module() -> HostModuleSpec {
    HostModuleSpec {
        key: module_key(GC_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![
            function(
                "metric",
                vec![builtin(BuiltinType::Int)],
                builtin(BuiltinType::Int),
            ),
            function("exportReport", Vec::new(), builtin(BuiltinType::String)),
        ],
    }
}

fn json_module() -> HostModuleSpec {
    HostModuleSpec {
        key: module_key(JSON_MODULE_NAME),
        nominal_types: vec![json_value_key(), json_field_key()],
        functions: vec![
            function(
                "parseJson",
                vec![builtin(BuiltinType::String)],
                builtin(BuiltinType::Any),
            ),
            function(
                "stringifyJson",
                vec![builtin(BuiltinType::Any)],
                builtin(BuiltinType::String),
            ),
            function(
                "isValidJson",
                vec![builtin(BuiltinType::String)],
                builtin(BuiltinType::Bool),
            ),
            function(
                "parseJsonValue",
                vec![builtin(BuiltinType::String)],
                ExternalType::Nominal(json_value_key()),
            ),
            function(
                "stringifyJsonValue",
                vec![ExternalType::Nominal(json_value_key())],
                builtin(BuiltinType::String),
            ),
            function("valueType", vec![builtin(BuiltinType::Any)], builtin(BuiltinType::String)),
            function("text", vec![builtin(BuiltinType::Any)], builtin(BuiltinType::String)),
        ],
    }
}

fn http_module() -> HostModuleSpec {
    let request = ExternalType::Nominal(http_type_key("Request"));
    let response = ExternalType::Nominal(http_type_key("Response"));
    let config = ExternalType::Nominal(http_type_key("ServerConfig"));
    let header = ExternalType::Nominal(http_type_key("Header"));
    let headers = ExternalType::Array(Box::new(header));
    let server_handle = ExternalType::Nominal(http_type_key("ServerHandle"));
    let server_address = ExternalType::Nominal(http_type_key("ServerAddress"));
    let response_handle = ExternalType::Nominal(http_type_key("ResponseHandle"));
    let transfer_result = ExternalType::Nominal(http_type_key("TransferResult"));
    let shutdown_result = ExternalType::Nominal(http_type_key("ShutdownResult"));
    let task = |result| ExternalType::Task(Box::new(result));
    let handler = ExternalType::Function(vec![request.clone()], Box::new(task(response.clone())));
    let live_handler = ExternalType::Function(
        vec![request.clone(), response_handle.clone()],
        Box::new(task(ExternalType::Builtin(BuiltinType::Void))),
    );
    let functions = vec![
        function(
            "serveHttp",
            vec![config.clone(), handler.clone()],
            task(ExternalType::Builtin(BuiltinType::Void)),
        ),
        function(
            "rateLimitConsume",
            vec![
                builtin(BuiltinType::String),
                builtin(BuiltinType::String),
                builtin(BuiltinType::Int),
                builtin(BuiltinType::Int),
            ],
            ExternalType::Nominal(http_type_key("RateLimitDecision")),
        ),
        function(
            "listenHttp",
            vec![config.clone(), handler.clone()],
            task(server_handle.clone()),
        ),
        function(
            "listenHttpNodeTargets",
            vec![config.clone(), handler],
            task(server_handle.clone()),
        ),
        function(
            "listenHttpLiveNodeTargets",
            vec![config, live_handler],
            task(server_handle.clone()),
        ),
        function(
            "liveWriteHead",
            vec![
                response_handle.clone(),
                builtin(BuiltinType::Int),
                headers.clone(),
            ],
            builtin(BuiltinType::Bool),
        ),
        function(
            "liveWrite",
            vec![response_handle.clone(), builtin(BuiltinType::Bytes)],
            builtin(BuiltinType::Bool),
        ),
        function(
            "liveEnd",
            vec![response_handle.clone(), builtin(BuiltinType::Bytes)],
            builtin(BuiltinType::Bool),
        ),
        function(
            "liveEndWithCallback",
            vec![response_handle.clone(), builtin(BuiltinType::Bytes)],
            task(ExternalType::Optional(Box::new(ExternalType::Nominal(
                ExternalNominalType { module: "std.nodeTypesTypes".to_owned(), name: "Value".to_owned() },
            )))),
        ),
        function(
            "liveHeadersSent",
            vec![response_handle.clone()],
            builtin(BuiltinType::Bool),
        ),
        function(
            "liveDestroy",
            vec![response_handle.clone()],
            builtin(BuiltinType::Void),
        ),
        function(
            "liveSendFile",
            vec![response_handle.clone(), response],
            task(transfer_result),
        ),
        function(
            "liveSend",
            vec![
                response_handle.clone(),
                builtin(BuiltinType::Int),
                headers.clone(),
                builtin(BuiltinType::Bytes),
            ],
            builtin(BuiltinType::Bool),
        ),
        function(
            "liveWriteInformation",
            vec![
                response_handle.clone(),
                builtin(BuiltinType::Int),
                headers.clone(),
            ],
            task(ExternalType::Builtin(BuiltinType::Void)),
        ),
        function(
            "liveAddTrailers",
            vec![response_handle.clone(), headers],
            builtin(BuiltinType::Bool),
        ),
        function(
            "serverAddress",
            vec![server_handle.clone()],
            ExternalType::Optional(Box::new(server_address)),
        ),
        function(
            "closeServer",
            vec![server_handle.clone(), builtin(BuiltinType::Int)],
            task(shutdown_result.clone()),
        ),
        function("serverClosed", vec![server_handle], task(shutdown_result)),
        function("requestBodyChunk", vec![ExternalType::Nominal(http_type_key("RequestBodyStream"))], task(builtin(BuiltinType::Bytes))),
        function("requestBody", vec![ExternalType::Nominal(http_type_key("RequestBodyStream"))], task(builtin(BuiltinType::Bytes))),
        function("requestBodyTrailers", vec![ExternalType::Nominal(http_type_key("RequestBodyStream"))],
            ExternalType::Array(Box::new(builtin(BuiltinType::String)))),
        function(
            "liveEndWithHeadAndCallback",
            vec![ExternalType::Nominal(http_type_key("ResponseHandle")), builtin(BuiltinType::Int),
                ExternalType::Array(Box::new(ExternalType::Nominal(http_type_key("Header")))), builtin(BuiltinType::Bytes)],
            task(ExternalType::Optional(Box::new(ExternalType::Nominal(
                ExternalNominalType { module: "std.nodeTypesTypes".to_owned(), name: "Value".to_owned() },
            )))),
        ),
        function("liveWaitDrain", vec![ExternalType::Nominal(http_type_key("ResponseHandle"))],
            task(builtin(BuiltinType::Void))),
        function("liveNext", vec![ExternalType::Nominal(http_type_key("ResponseHandle"))],
            builtin(BuiltinType::Bool)),
        function("liveNextWithHeaders", vec![ExternalType::Nominal(http_type_key("ResponseHandle")),
            builtin(BuiltinType::Int), ExternalType::Array(Box::new(ExternalType::Nominal(http_type_key("Header"))))],
            builtin(BuiltinType::Bool)),
        function("liveNextWithError", vec![ExternalType::Nominal(http_type_key("ResponseHandle")),
            builtin(BuiltinType::Int), ExternalType::Array(Box::new(ExternalType::Nominal(http_type_key("Header")))),
            builtin(BuiltinType::Int), builtin(BuiltinType::String)], builtin(BuiltinType::Bool)),
        function("serverDisconnect", vec![ExternalType::Nominal(http_type_key("ServerHandle")),
            builtin(BuiltinType::Int)], builtin(BuiltinType::Bool)),
        function("serverEvent", vec![ExternalType::Nominal(http_type_key("ServerHandle"))],
            task(builtin(BuiltinType::Int))),
        function("socketControl", vec![ExternalType::Nominal(http_type_key("ServerHandle")),
            builtin(BuiltinType::Int), builtin(BuiltinType::Int), builtin(BuiltinType::Int)],
            builtin(BuiltinType::Int)),
        function("serverTimeout", vec![ExternalType::Nominal(http_type_key("ServerHandle")),
            builtin(BuiltinType::Int), builtin(BuiltinType::Int)], builtin(BuiltinType::Bool)),
        function("socketRead", vec![ExternalType::Nominal(http_type_key("ServerHandle")),
            builtin(BuiltinType::Int)], builtin(BuiltinType::Bytes)),
        function("socketWrite", vec![ExternalType::Nominal(http_type_key("ServerHandle")),
            builtin(BuiltinType::Int), builtin(BuiltinType::Bytes), builtin(BuiltinType::Bool)],
            builtin(BuiltinType::Bool)),
    ];
    HostModuleSpec {
        key: module_key(HTTP_MODULE_NAME),
        nominal_types: [
            "ServerConfig",
            "ServerHandle",
            "ServerAddress",
            "ShutdownResult",
            "Header",
            "Request",
            "MultipartPart",
            "Response",
            "ResponseHandle",
            "TransferResult",
            "RateLimitDecision",
        ]
        .into_iter()
        .map(http_type_key)
        .collect(),
        functions,
    }
}

fn https_module() -> HostModuleSpec {
    HostModuleSpec {
        key: module_key(HTTPS_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![function(
            "transfer",
            vec![builtin(BuiltinType::String), builtin(BuiltinType::Bytes)],
            ExternalType::Task(Box::new(builtin(BuiltinType::Bool))),
        )],
    }
}

fn http_router_module() -> HostModuleSpec {
    let route_index = ExternalType::Nominal(http_router_type_key("RouteIndex"));
    HostModuleSpec {
        key: module_key(HTTP_ROUTER_MODULE_NAME),
        nominal_types: vec![http_router_type_key("RouteIndex")],
        functions: vec![
            function(
                "compileRoutes",
                vec![
                    ExternalType::Array(Box::new(builtin(BuiltinType::String))),
                    ExternalType::Array(Box::new(builtin(BuiltinType::String))),
                ],
                route_index.clone(),
            ),
            function(
                "matchRoute",
                vec![
                    route_index.clone(),
                    builtin(BuiltinType::String),
                    builtin(BuiltinType::String),
                ],
                builtin(BuiltinType::Int),
            ),
            function(
                "resolveRoute",
                vec![
                    route_index,
                    builtin(BuiltinType::String),
                    builtin(BuiltinType::String),
                ],
                builtin(BuiltinType::Int),
            ),
        ],
    }
}

fn database_module() -> HostModuleSpec {
    let database = ExternalType::Nominal(database_type_key("Database"));
    let transaction = ExternalType::Nominal(database_type_key("Transaction"));
    let sql_value = ExternalType::Nominal(database_type_key("SqlValue"));
    let parameters = ExternalType::Array(Box::new(sql_value.clone()));
    let rows = ExternalType::Array(Box::new(ExternalType::Array(Box::new(sql_value))));
    HostModuleSpec {
        key: module_key(DATABASE_MODULE_NAME),
        nominal_types: vec![
            database_type_key("Database"),
            database_type_key("Transaction"),
            database_type_key("SqlValue"),
        ],
        functions: vec![
            function(
                "openDatabase",
                vec![builtin(BuiltinType::String)],
                ExternalType::Task(Box::new(database.clone())),
            ),
            function(
                "queryDatabase",
                vec![
                    database.clone(),
                    builtin(BuiltinType::String),
                    parameters.clone(),
                ],
                ExternalType::Task(Box::new(rows.clone())),
            ),
            function(
                "executeDatabase",
                vec![
                    database.clone(),
                    builtin(BuiltinType::String),
                    parameters.clone(),
                ],
                ExternalType::Task(Box::new(builtin(BuiltinType::Int))),
            ),
            function(
                "closeDatabase",
                vec![database.clone()],
                ExternalType::Task(Box::new(builtin(BuiltinType::Void))),
            ),
            function(
                "beginDatabaseTransaction",
                vec![ExternalType::Nominal(database_type_key("Database"))],
                ExternalType::Task(Box::new(transaction.clone())),
            ),
            function(
                "queryDatabaseTransaction",
                vec![
                    transaction.clone(),
                    builtin(BuiltinType::String),
                    parameters.clone(),
                ],
                ExternalType::Task(Box::new(rows.clone())),
            ),
            function(
                "executeDatabaseTransaction",
                vec![
                    transaction.clone(),
                    builtin(BuiltinType::String),
                    parameters.clone(),
                ],
                ExternalType::Task(Box::new(builtin(BuiltinType::Int))),
            ),
            function(
                "commitDatabaseTransaction",
                vec![transaction.clone()],
                ExternalType::Task(Box::new(builtin(BuiltinType::Void))),
            ),
            function(
                "rollbackDatabaseTransaction",
                vec![transaction],
                ExternalType::Task(Box::new(builtin(BuiltinType::Void))),
            ),
            function(
                "queryDatabaseOrNull",
                vec![
                    ExternalType::Nominal(database_type_key("Database")),
                    builtin(BuiltinType::String),
                    ExternalType::Array(Box::new(ExternalType::Nominal(database_type_key(
                        "SqlValue",
                    )))),
                ],
                ExternalType::Task(Box::new(ExternalType::Optional(Box::new(
                    ExternalType::Array(Box::new(ExternalType::Array(Box::new(
                        ExternalType::Nominal(database_type_key("SqlValue")),
                    )))),
                )))),
            ),
            function(
                "executeDatabaseOrNull",
                vec![
                    ExternalType::Nominal(database_type_key("Database")),
                    builtin(BuiltinType::String),
                    ExternalType::Array(Box::new(ExternalType::Nominal(database_type_key(
                        "SqlValue",
                    )))),
                ],
                ExternalType::Task(Box::new(ExternalType::Optional(Box::new(
                    ExternalType::Builtin(BuiltinType::Int),
                )))),
            ),
            function(
                "executeDatabaseTransactionOrNull",
                vec![
                    ExternalType::Nominal(database_type_key("Transaction")),
                    builtin(BuiltinType::String),
                    ExternalType::Array(Box::new(ExternalType::Nominal(database_type_key(
                        "SqlValue",
                    )))),
                ],
                ExternalType::Task(Box::new(ExternalType::Optional(Box::new(
                    ExternalType::Builtin(BuiltinType::Int),
                )))),
            ),
            function(
                "queryDatabaseTransactionOrNull",
                vec![
                    ExternalType::Nominal(database_type_key("Transaction")),
                    builtin(BuiltinType::String),
                    ExternalType::Array(Box::new(ExternalType::Nominal(database_type_key(
                        "SqlValue",
                    )))),
                ],
                ExternalType::Task(Box::new(ExternalType::Optional(Box::new(
                    ExternalType::Array(Box::new(ExternalType::Array(Box::new(
                        ExternalType::Nominal(database_type_key("SqlValue")),
                    )))),
                )))),
            ),
            function(
                "queryDatabaseSync",
                vec![
                    database.clone(),
                    builtin(BuiltinType::String),
                    parameters.clone(),
                ],
                rows.clone(),
            ),
            function(
                "executeDatabaseBatchOrNull",
                vec![
                    database.clone(),
                    ExternalType::Array(Box::new(builtin(BuiltinType::String))),
                    ExternalType::Array(Box::new(parameters)),
                ],
                ExternalType::Task(Box::new(ExternalType::Optional(Box::new(builtin(
                    BuiltinType::Int,
                ))))),
            ),
            function(
                "observeDatabaseRevision",
                vec![database],
                ExternalType::Optional(Box::new(builtin(BuiltinType::Int))),
            ),
        ],
    }
}

fn string_module() -> HostModuleSpec {
    let string = builtin(BuiltinType::String);
    let integer = builtin(BuiltinType::Int);
    let boolean = builtin(BuiltinType::Bool);
    HostModuleSpec {
        key: module_key(STRING_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![
            function("byteLength", vec![string.clone()], integer.clone()),
            function("scalarLength", vec![string.clone()], integer.clone()),
            function(
                "sliceScalars",
                vec![string.clone(), integer.clone(), integer.clone()],
                string.clone(),
            ),
            function(
                "concat",
                vec![string.clone(), string.clone()],
                string.clone(),
            ),
            function("trim", vec![string.clone()], string.clone()),
            function("toLower", vec![string.clone()], string.clone()),
            function("toUpper", vec![string.clone()], string.clone()),
            function(
                "contains",
                vec![string.clone(), string.clone()],
                boolean.clone(),
            ),
            function(
                "startsWith",
                vec![string.clone(), string.clone()],
                boolean.clone(),
            ),
            function(
                "endsWith",
                vec![string.clone(), string.clone()],
                boolean.clone(),
            ),
            function(
                "indexOf",
                vec![string.clone(), string.clone()],
                integer.clone(),
            ),
            function(
                "replace",
                vec![string.clone(), string.clone(), string.clone()],
                string.clone(),
            ),
            function(
                "split",
                vec![string.clone(), string.clone()],
                ExternalType::Array(Box::new(builtin(BuiltinType::String))),
            ),
            function("integerToString", vec![integer], string),
            function(
                "concatParts",
                vec![ExternalType::Array(Box::new(builtin(BuiltinType::String)))],
                builtin(BuiltinType::String),
            ),
            function(
                "indexOfFrom",
                vec![
                    builtin(BuiltinType::String),
                    builtin(BuiltinType::String),
                    builtin(BuiltinType::Int),
                ],
                builtin(BuiltinType::Int),
            ),
            function(
                "allAsciiIn",
                vec![builtin(BuiltinType::String), builtin(BuiltinType::String)],
                builtin(BuiltinType::Bool),
            ),
            function("callableName", vec![builtin(BuiltinType::Any)], builtin(BuiltinType::String)),
        ],
    }
}

fn bytes_module() -> HostModuleSpec {
    let bytes = builtin(BuiltinType::Bytes);
    let integer = builtin(BuiltinType::Int);
    let boolean = builtin(BuiltinType::Bool);
    HostModuleSpec {
        key: module_key(BYTES_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![
            function(
                "fromString",
                vec![builtin(BuiltinType::String)],
                bytes.clone(),
            ),
            function("length", vec![bytes.clone()], integer.clone()),
            function(
                "byteAt",
                vec![bytes.clone(), integer.clone()],
                ExternalType::Optional(Box::new(integer.clone())),
            ),
            function(
                "slice",
                vec![bytes.clone(), integer.clone(), integer.clone()],
                bytes.clone(),
            ),
            function(
                "startsWith",
                vec![bytes.clone(), bytes.clone()],
                boolean.clone(),
            ),
            function(
                "contains",
                vec![bytes.clone(), bytes.clone()],
                boolean.clone(),
            ),
            function(
                "containsAsciiIgnoreCase",
                vec![bytes, builtin(BuiltinType::String)],
                boolean,
            ),
        ],
    }
}

fn process_args_module() -> HostModuleSpec {
    HostModuleSpec {
        key: module_key(PROCESS_ARGS_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![function(
            "arguments",
            Vec::new(),
            ExternalType::Array(Box::new(builtin(BuiltinType::String))),
        )],
    }
}

fn environment_module() -> HostModuleSpec {
    let string = builtin(BuiltinType::String);
    HostModuleSpec {
        key: module_key(ENVIRONMENT_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![
            function(
                "getEnvironmentVariable",
                vec![string.clone()],
                string.clone(),
            ),
            function(
                "lookupEnvironmentVariable",
                vec![string.clone()],
                ExternalType::Optional(Box::new(string.clone())),
            ),
            function(
                "setEnvironmentVariable",
                vec![string.clone(), string.clone()],
                builtin(BuiltinType::Void),
            ),
            function(
                "removeEnvironmentVariable",
                vec![string],
                builtin(BuiltinType::Bool),
            ),
            function(
                "environmentGeneration",
                Vec::new(),
                builtin(BuiltinType::Int),
            ),
        ],
    }
}

fn clock_module() -> HostModuleSpec {
    let integer = builtin(BuiltinType::Int);
    HostModuleSpec {
        key: module_key(CLOCK_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![
            function("unixSeconds", Vec::new(), integer.clone()),
            function("unixMilliseconds", Vec::new(), integer.clone()),
            function("monotonicMilliseconds", Vec::new(), integer.clone()),
            function(
                "sleep",
                vec![integer],
                ExternalType::Task(Box::new(builtin(BuiltinType::Void))),
            ),
        ],
    }
}

fn datetime_module() -> HostModuleSpec {
    let integer = builtin(BuiltinType::Int);
    let string = builtin(BuiltinType::String);
    HostModuleSpec {
        key: module_key(DATETIME_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![
            function(
                "formatUtc",
                vec![integer.clone(), string.clone()],
                string.clone(),
            ),
            function(
                "parseUtc",
                vec![string.clone(), string.clone()],
                ExternalType::Optional(Box::new(integer)),
            ),
        ],
    }
}

fn filesystem_module() -> HostModuleSpec {
    let string = builtin(BuiltinType::String);
    let metadata = ExternalType::Nominal(filesystem_type_key("FileMetadata"));
    HostModuleSpec {
        key: module_key(FILESYSTEM_MODULE_NAME),
        nominal_types: vec![filesystem_type_key("FileMetadata")],
        functions: vec![
            function("entryDirectory", Vec::new(), string.clone()),
            function("currentDirectory", Vec::new(), string.clone()),
            function("absolutePath", vec![string.clone()], string.clone()),
            function("canonicalize", vec![string.clone()], string.clone()),
            function("exists", vec![string.clone()], builtin(BuiltinType::Bool)),
            function("metadata", vec![string], metadata),
            function(
                "isFile",
                vec![builtin(BuiltinType::String)],
                builtin(BuiltinType::Bool),
            ),
            function(
                "isDirectory",
                vec![builtin(BuiltinType::String)],
                builtin(BuiltinType::Bool),
            ),
            function(
                "createDirectory",
                vec![builtin(BuiltinType::String)],
                builtin(BuiltinType::Bool),
            ),
            function(
                "writeBytes",
                vec![builtin(BuiltinType::String), builtin(BuiltinType::Bytes)],
                builtin(BuiltinType::Bool),
            ),
            function(
                "writeBytesNew",
                vec![builtin(BuiltinType::String), builtin(BuiltinType::Bytes)],
                builtin(BuiltinType::Bool),
            ),
            function(
                "removeFile",
                vec![builtin(BuiltinType::String)],
                builtin(BuiltinType::Bool),
            ),
            function(
                "readText",
                vec![builtin(BuiltinType::String)],
                builtin(BuiltinType::String),
            ),
        ],
    }
}

fn filesystem_async_module() -> HostModuleSpec {
    let string = builtin(BuiltinType::String);
    let bytes = builtin(BuiltinType::Bytes);
    let task = |result| ExternalType::Task(Box::new(result));
    HostModuleSpec {
        key: module_key(FILESYSTEM_ASYNC_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![
            function(
                "existsAsync",
                vec![string.clone()],
                task(builtin(BuiltinType::Bool)),
            ),
            function(
                "isFileAsync",
                vec![string.clone()],
                task(builtin(BuiltinType::Bool)),
            ),
            function(
                "isDirectoryAsync",
                vec![string.clone()],
                task(builtin(BuiltinType::Bool)),
            ),
            function(
                "createDirectoryAsync",
                vec![string.clone()],
                task(builtin(BuiltinType::Bool)),
            ),
            function(
                "writeBytesAsync",
                vec![string.clone(), bytes.clone()],
                task(builtin(BuiltinType::Bool)),
            ),
            function(
                "writePrivateBytesAsync",
                vec![string.clone(), bytes.clone()],
                task(builtin(BuiltinType::Bool)),
            ),
            function(
                "writeBytesNewAsync",
                vec![string.clone(), bytes.clone()],
                task(builtin(BuiltinType::Bool)),
            ),
            function(
                "removeFileAsync",
                vec![string.clone()],
                task(builtin(BuiltinType::Bool)),
            ),
            function(
                "commitFileAsync",
                vec![string.clone()],
                task(builtin(BuiltinType::Bool)),
            ),
            function(
                "tryLockAsync",
                vec![string.clone()],
                task(builtin(BuiltinType::Bool)),
            ),
            function(
                "unlockAsync",
                vec![string],
                task(builtin(BuiltinType::Bool)),
            ),
        ],
    }
}

fn url_module() -> HostModuleSpec {
    let string = builtin(BuiltinType::String);
    HostModuleSpec {
        key: module_key(URL_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![
            function(
                "parseQueryPairs",
                vec![string.clone()],
                ExternalType::Array(Box::new(ExternalType::Array(Box::new(string.clone())))),
            ),
            function(
                "decodePathSegment",
                vec![string.clone()],
                ExternalType::Optional(Box::new(string)),
            ),
        ],
    }
}

fn crypto_module() -> HostModuleSpec {
    let string = builtin(BuiltinType::String);
    let integer = builtin(BuiltinType::Int);
    let signing_key = ExternalType::Nominal(crypto_type_key("SigningKey"));
    let verifying_key = ExternalType::Nominal(crypto_type_key("VerificationKey"));
    HostModuleSpec {
        key: module_key(CRYPTO_MODULE_NAME),
        nominal_types: vec![
            crypto_type_key("SigningKey"),
            crypto_type_key("VerificationKey"),
        ],
        functions: vec![
            function(
                "loadSigningKey",
                vec![string.clone(), string.clone()],
                signing_key.clone(),
            ),
            function(
                "loadVerificationKey",
                vec![string.clone()],
                verifying_key.clone(),
            ),
            function(
                "signEd25519",
                vec![signing_key, string.clone()],
                string.clone(),
            ),
            function(
                "verifyEd25519",
                vec![verifying_key, string.clone(), string.clone()],
                builtin(BuiltinType::Bool),
            ),
            function("sha256Hex", vec![string.clone()], string.clone()),
            function("randomToken", vec![integer], string.clone()),
            function("uuid", Vec::new(), string.clone()),
            function("base64UrlEncode", vec![string.clone()], string.clone()),
            function(
                "base64UrlDecode",
                vec![string.clone()],
                ExternalType::Optional(Box::new(string.clone())),
            ),
            function(
                "bcryptVerify",
                vec![string.clone(), string.clone()],
                ExternalType::Task(Box::new(builtin(BuiltinType::Bool))),
            ),
            function("ed25519KeypairHex", Vec::new(), string.clone()),
            function(
                "hmacSha256",
                vec![builtin(BuiltinType::Bytes), builtin(BuiltinType::Bytes)],
                builtin(BuiltinType::Bytes),
            ),
            function("sha1Base64", vec![string.clone()], string.clone()),
            function("sha1Base64Bytes", vec![builtin(BuiltinType::Bytes)], string),
        ],
    }
}

fn node_types_module() -> HostModuleSpec {
    let nominal = ExternalNominalType {
        module: "std.nodeTypesTypes".to_owned(),
        name: "Value".to_owned(),
    };
    let value = ExternalType::Nominal(nominal.clone());
    let string = builtin(BuiltinType::String);
    HostModuleSpec {
        key: module_key(NODE_TYPES_MODULE_NAME),
        nominal_types: vec![nominal],
        functions: vec![
            function("getProperty", vec![value.clone(); 2], value.clone()),
            function("callMethod", vec![value.clone(); 3], value.clone()),
            function("callFunction", vec![value.clone(); 2], value.clone()),
            function("toString", vec![value.clone()], string.clone()),
            function("fromJson", vec![string.clone()], value.clone()),
            function("setProperty", vec![value.clone(); 3], value.clone()),
            function("createDictionary", vec![], value.clone()),
            function("isObject", vec![value.clone()], value.clone()),
            function("copyProperties", vec![value.clone(); 2], value.clone()),
            function("loadViewEngine", vec![string.clone()], value.clone()),
            function("callFunctionWithCallback", vec![value.clone(); 2], value.clone()),
            function("stringify", vec![value.clone()], string.clone()),
            function("typeOf", vec![value.clone()], string),
            function("logError", vec![value.clone()], value.clone()),
            function("truncateNumber", vec![value.clone()], value),
        ],
    }
}

fn regexp_module() -> HostModuleSpec {
    use crate::regexp_runtime::key;
    let expression = ExternalType::Nominal(key("RegExp"));
    let string = builtin(BuiltinType::String);
    let integer = builtin(BuiltinType::Int);
    HostModuleSpec {
        key: module_key(REGEXP_MODULE_NAME),
        nominal_types: ["RegExp", "RegExpCapture", "RegExpMatch", "RegExpCompilation"]
            .into_iter().map(key).collect(),
        functions: vec![
            function("compile", vec![string.clone(), string.clone()], ExternalType::Nominal(key("RegExpCompilation"))),
            function("exec", vec![expression.clone(), string.clone()],
                ExternalType::Optional(Box::new(ExternalType::Nominal(key("RegExpMatch"))))),
            function("lastIndex", vec![expression.clone()], integer.clone()),
            function("setLastIndex", vec![expression.clone(), integer], builtin(BuiltinType::Void)),
            function("source", vec![expression.clone()], string.clone()),
            function("flags", vec![expression], string),
        ],
    }
}

fn inflation_key() -> ExternalNominalType {
    ExternalNominalType {
        module: "std.compressionTypes".to_owned(),
        name: "Inflation".to_owned(),
    }
}

fn compression_module() -> HostModuleSpec {
    HostModuleSpec {
        key: module_key(COMPRESSION_MODULE_NAME),
        nominal_types: vec![inflation_key()],
        functions: vec![function(
            "inflate",
            vec![builtin(BuiltinType::Bytes), builtin(BuiltinType::String), builtin(BuiltinType::Int)],
            ExternalType::Nominal(inflation_key()),
        )],
    }
}

fn call_compression(
    function: HostFunctionId,
    arguments: &[RuntimeValue],
    context: &HostCallContext<'_>,
) -> Result<RuntimeValue, String> {
    let (0, [RuntimeValue::Bytes(input), RuntimeValue::String(encoding), RuntimeValue::Integer(limit)]) =
        (function.ordinal(), arguments)
    else {
        return Err("intrinsic.compression.inflate expects bytes, an encoding and a limit".to_owned());
    };
    let (status, bytes) = crate::compression_runtime::inflate(input, encoding, *limit);
    context.external_struct_value(&inflation_key(), &[
        ("status".to_owned(), RuntimeValue::Integer(status)),
        ("bytes".to_owned(), RuntimeValue::Bytes(bytes.into())),
    ]).map_err(|error| format!("{error:?}"))
}

fn encoding_module() -> HostModuleSpec {
    HostModuleSpec {
        key: module_key(ENCODING_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![function(
            "decode",
            vec![builtin(BuiltinType::Bytes), builtin(BuiltinType::String)],
            ExternalType::Optional(Box::new(builtin(BuiltinType::String))),
        )],
    }
}

fn call_encoding(function: HostFunctionId, arguments: &[RuntimeValue]) -> Result<RuntimeValue, String> {
    let (0, [RuntimeValue::Bytes(bytes), RuntimeValue::String(charset)]) =
        (function.ordinal(), arguments)
    else {
        return Err("intrinsic.encoding.decode expects bytes and a charset".to_owned());
    };
    let label = charset.trim().to_ascii_lowercase();
    let normalized: String = label.chars().filter(char::is_ascii_alphanumeric).collect();
    let encoding = match normalized.as_str() {
        "latin1" | "iso88591" | "binary" => {
            let text: String = bytes.iter().copied().map(char::from).collect();
            return Ok(RuntimeValue::String(Arc::from(text)));
        }
        "utf8" | "unicode11utf8" => encoding_rs::UTF_8,
        "utf16" => {
            let big_endian = bytes.starts_with(&[0xfe, 0xff])
                || !bytes.starts_with(&[0xff, 0xfe])
                    && bytes.chunks_exact(2).take(64).map(|pair| match pair {
                        [0, 1..=127] => 1,
                        [1..=127, 0] => -1,
                        _ => 0,
                    }).sum::<i32>() > 0;
            if big_endian { encoding_rs::UTF_16BE } else { encoding_rs::UTF_16LE }
        }
        "utf16le" | "ucs2" | "ucs2le" => encoding_rs::UTF_16LE,
        "utf16be" => encoding_rs::UTF_16BE,
        "1252" | "windows1252" | "win1252" | "cp1252" | "msansi" => encoding_rs::WINDOWS_1252,
        _ => match encoding_rs::Encoding::for_label(label.as_bytes()) {
            Some(encoding) => encoding,
            None => return Ok(RuntimeValue::Null),
        },
    };
    let (text, _) = encoding.decode_with_bom_removal(bytes);
    Ok(RuntimeValue::String(Arc::from(text.as_ref())))
}

fn markdown_module() -> HostModuleSpec {
    let string = builtin(BuiltinType::String);
    HostModuleSpec {
        key: module_key(MARKDOWN_MODULE_NAME),
        nominal_types: Vec::new(),
        functions: vec![function("renderHtml", vec![string.clone()], string)],
    }
}

fn call_markdown(
    function: HostFunctionId,
    arguments: &[RuntimeValue],
) -> Result<RuntimeValue, String> {
    let [RuntimeValue::String(source)] = arguments else {
        return Err("intrinsic.markdown.renderHtml expects one string".to_owned());
    };
    if function.ordinal() != 0 {
        return Err("intrinsic.markdown function identity is invalid".to_owned());
    }
    use pulldown_cmark::{Event, Options, Parser, html};

    let options = Options::ENABLE_GFM
        | Options::ENABLE_TABLES
        | Options::ENABLE_STRIKETHROUGH
        | Options::ENABLE_TASKLISTS;
    let parser = Parser::new_ext(source, options).map(|event| match event {
        Event::Html(_) | Event::InlineHtml(_) => Event::Html("<!-- raw HTML omitted -->".into()),
        Event::Start(pulldown_cmark::Tag::Link {
            link_type,
            dest_url,
            title,
            id,
        }) => Event::Start(pulldown_cmark::Tag::Link {
            link_type,
            dest_url: if safe_markdown_url(&dest_url) {
                dest_url
            } else {
                "".into()
            },
            title,
            id,
        }),
        Event::Start(pulldown_cmark::Tag::Image {
            link_type,
            dest_url,
            title,
            id,
        }) => Event::Start(pulldown_cmark::Tag::Image {
            link_type,
            dest_url: if safe_markdown_url(&dest_url) {
                dest_url
            } else {
                "".into()
            },
            title,
            id,
        }),
        _ => event,
    });
    let mut rendered = String::new();
    html::push_html(&mut rendered, parser);
    Ok(RuntimeValue::String(Arc::from(rendered)))
}

fn safe_markdown_url(destination: &str) -> bool {
    let normalized = destination
        .chars()
        .filter(|character| !character.is_control() && !character.is_whitespace())
        .flat_map(char::to_lowercase)
        .collect::<String>();
    let Some(colon) = normalized.find(':') else {
        return true;
    };
    let Some(boundary) = normalized.find(['/', '?', '#']) else {
        return matches!(&normalized[..colon], "http" | "https" | "mailto" | "tel");
    };
    if colon > boundary {
        return true;
    }
    matches!(&normalized[..colon], "http" | "https" | "mailto" | "tel")
}

fn validate_crypto_layout(types: &TypeStore) -> Result<CryptoAbi, String> {
    let declaration = |name: &str| {
        let key = crypto_type_key(name);
        let declaration = types
            .external_nominal_declaration(&key)
            .ok_or_else(|| format!("std.crypto.{name} is not linked"))?;
        let Some(ExternalNominalLayout::Struct(fields)) = types.external_nominal_layout(&key)
        else {
            return Err(format!("std.crypto.{name} must have a struct layout"));
        };
        if fields.len() != 1
            || fields[0].name != "token"
            || types.get(fields[0].ty).ok() != Some(&TypeKind::Builtin(BuiltinType::Int))
        {
            return Err(format!(
                "std.crypto.{name} has an invalid capability layout"
            ));
        }
        Ok(declaration)
    };
    Ok(CryptoAbi {
        signing_key: declaration("SigningKey")?,
        verifying_key: declaration("VerificationKey")?,
    })
}

fn crypto_capability(declaration: crate::semantic::DeclarationId, token: i64) -> RuntimeValue {
    RuntimeValue::Struct {
        declaration,
        type_arguments: Arc::from([]),
        fields: Arc::from([("token".to_owned(), RuntimeValue::Integer(token))]),
    }
}

fn crypto_token(
    value: &RuntimeValue,
    expected: crate::semantic::DeclarationId,
) -> Result<i64, String> {
    let RuntimeValue::Struct {
        declaration,
        fields,
        ..
    } = value
    else {
        return Err("cryptographic operation expects a host key capability".to_owned());
    };
    if *declaration != expected {
        return Err("cryptographic key capability has the wrong nominal type".to_owned());
    }
    match runtime_struct_field(fields, "token")? {
        RuntimeValue::Integer(token) if *token > 0 => Ok(*token),
        _ => Err("cryptographic key capability is invalid".to_owned()),
    }
}

fn decode_hex(text: &str, expected_len: usize) -> Result<Vec<u8>, String> {
    if text.len() != expected_len * 2 {
        return Err(format!(
            "hexadecimal key must encode exactly {expected_len} bytes"
        ));
    }
    let mut bytes = Vec::with_capacity(expected_len);
    let (pairs, remainder) = text.as_bytes().as_chunks::<2>();
    debug_assert!(remainder.is_empty());
    for pair in pairs {
        let high = hex_nibble(pair[0])
            .ok_or_else(|| "hexadecimal key contains an invalid digit".to_owned())?;
        let low = hex_nibble(pair[1])
            .ok_or_else(|| "hexadecimal key contains an invalid digit".to_owned())?;
        bytes.push((high << 4) | low);
    }
    Ok(bytes)
}

fn hex_nibble(byte: u8) -> Option<u8> {
    match byte {
        b'0'..=b'9' => Some(byte - b'0'),
        b'a'..=b'f' => Some(byte - b'a' + 10),
        b'A'..=b'F' => Some(byte - b'A' + 10),
        _ => None,
    }
}

fn hex_encode(bytes: &[u8]) -> String {
    const HEX: &[u8; 16] = b"0123456789abcdef";
    let mut output = String::with_capacity(bytes.len() * 2);
    for byte in bytes {
        output.push(HEX[(byte >> 4) as usize] as char);
        output.push(HEX[(byte & 0x0f) as usize] as char);
    }
    output
}

fn hmac_sha256_bytes(key: &[u8], message: &[u8]) -> bytes::Bytes {
    let key = ring::hmac::Key::new(ring::hmac::HMAC_SHA256, key);
    let tag = ring::hmac::sign(&key, message);
    bytes::Bytes::copy_from_slice(tag.as_ref())
}

fn validate_filesystem_layout(types: &TypeStore) -> Result<FilesystemAbi, String> {
    let key = filesystem_type_key("FileMetadata");
    let declaration = types
        .external_nominal_declaration(&key)
        .ok_or_else(|| "std.fs.FileMetadata is not linked".to_owned())?;
    let Some(ExternalNominalLayout::Struct(fields)) = types.external_nominal_layout(&key) else {
        return Err("std.fs.FileMetadata must have a struct layout".to_owned());
    };
    if fields.len() != 5 {
        return Err("std.fs.FileMetadata has an invalid field count".to_owned());
    }
    for (name, expected) in [
        ("isFile", TypeKind::Builtin(BuiltinType::Bool)),
        ("isDirectory", TypeKind::Builtin(BuiltinType::Bool)),
        ("length", TypeKind::Builtin(BuiltinType::Int)),
    ] {
        let mut found = fields.iter().filter(|field| field.name == name);
        let field = found
            .next()
            .ok_or_else(|| format!("std.fs.FileMetadata is missing field '{name}'"))?;
        if found.next().is_some() || types.get(field.ty).ok() != Some(&expected) {
            return Err(format!(
                "std.fs.FileMetadata field '{name}' has an invalid type"
            ));
        }
    }
    for name in ["modifiedUnixSeconds", "modifiedUnixMilliseconds"] {
        let mut modified_fields = fields.iter().filter(|field| field.name == name);
        let modified = modified_fields
            .next()
            .ok_or_else(|| format!("std.fs.FileMetadata is missing field '{name}'"))?;
        if modified_fields.next().is_some()
            || !matches!(
                types.get(modified.ty),
                Ok(TypeKind::Optional(inner))
                    if matches!(types.get(*inner), Ok(TypeKind::Builtin(BuiltinType::Int)))
            )
        {
            return Err(format!("std.fs.FileMetadata field '{name}' must be int?"));
        }
    }
    Ok(FilesystemAbi {
        metadata: declaration,
    })
}

fn system_time_unix_seconds(value: SystemTime) -> Option<i64> {
    match value.duration_since(UNIX_EPOCH) {
        Ok(duration) => i64::try_from(duration.as_secs()).ok(),
        Err(error) => {
            let duration = error.duration();
            let seconds = duration
                .as_secs()
                .checked_add(u64::from(duration.subsec_nanos() > 0))?;
            i64::try_from(seconds).ok()?.checked_neg()
        }
    }
}

fn system_time_unix_milliseconds(value: SystemTime) -> Option<i64> {
    match value.duration_since(UNIX_EPOCH) {
        Ok(duration) => i64::try_from(duration.as_millis()).ok(),
        Err(error) => {
            let duration = error.duration();
            let milliseconds = duration
                .as_millis()
                .checked_add(u128::from(duration.subsec_nanos() % 1_000_000 > 0))?;
            i64::try_from(milliseconds).ok()?.checked_neg()
        }
    }
}

fn call_datetime(
    function: HostFunctionId,
    arguments: &[RuntimeValue],
) -> Result<RuntimeValue, String> {
    match (function.ordinal(), arguments) {
        (0, [RuntimeValue::Integer(seconds), RuntimeValue::String(format)]) => Ok(
            RuntimeValue::String(Arc::from(format_datetime_utc(*seconds, format)?)),
        ),
        (1, [RuntimeValue::String(value), RuntimeValue::String(format)]) => {
            let parsed = parse_datetime_utc(value, format)
                .map(RuntimeValue::Integer)
                .unwrap_or(RuntimeValue::Null);
            Ok(parsed)
        }
        _ => Err("intrinsic.datetime received invalid arguments".to_owned()),
    }
}

fn format_datetime_utc(seconds: i64, format: &str) -> Result<String, String> {
    if format.contains('\0') {
        return Err("UTC date-time format contains NUL".to_owned());
    }
    let normalized_format = normalize_datetime_locale_directives(format)?;
    if has_unsupported_datetime_format_directive(&normalized_format) {
        return Err("UTC date-time format uses an unsupported directive".to_owned());
    }
    let timestamp = chrono::DateTime::from_timestamp(seconds, 0)
        .ok_or_else(|| "UTC timestamp is outside the supported calendar range".to_owned())?;
    let year = chrono::Datelike::year(&timestamp);
    if !(-32767..=32767).contains(&year) {
        return Err("UTC timestamp is outside the supported calendar range".to_owned());
    }
    Ok(timestamp.format(&normalized_format).to_string())
}

fn normalize_datetime_locale_directives(format: &str) -> Result<String, String> {
    let bytes = format.as_bytes();
    let mut normalized = String::with_capacity(format.len());
    let mut index = 0;
    while index < bytes.len() {
        if bytes[index] != b'%' {
            let start = index;
            while index < bytes.len() && bytes[index] != b'%' {
                index += format[index..].chars().next().unwrap().len_utf8();
            }
            normalized.push_str(&format[start..index]);
            continue;
        }
        index += 1;
        let Some(directive) = bytes.get(index).copied() else {
            return Err("UTC date-time format uses an unsupported directive".to_owned());
        };
        if directive == b'%' {
            normalized.push_str("%%");
            index += 1;
            continue;
        }
        if matches!(directive, b'E' | b'O') {
            let Some(locale_directive) = bytes.get(index + 1).copied() else {
                return Err("UTC date-time format uses an unsupported directive".to_owned());
            };
            let allowed = match directive {
                b'E' => b"cCxXyY".contains(&locale_directive),
                b'O' => b"deHImMSuUVwWy".contains(&locale_directive),
                _ => false,
            };
            if !allowed {
                return Err("UTC date-time format uses an unsupported directive".to_owned());
            }
            normalized.push('%');
            normalized.push(char::from(locale_directive));
            index += 2;
            continue;
        }
        normalized.push('%');
        if directive.is_ascii() {
            normalized.push(char::from(directive));
            index += 1;
        } else {
            let character = format[index..].chars().next().unwrap();
            normalized.push(character);
            index += character.len_utf8();
        }
    }
    Ok(normalized)
}

fn has_unsupported_datetime_format_directive(format: &str) -> bool {
    let format_bytes = format.as_bytes();
    let mut index = 0;
    while index < format_bytes.len() {
        if format_bytes[index] != b'%' {
            index += 1;
            continue;
        }
        let directive_start = index;
        index += 1;
        let Some(mut directive) = format_bytes.get(index).copied() else {
            return true;
        };
        index += 1;
        let mut has_modifier = false;
        let mut colon_count = 0;
        if matches!(directive, b'E' | b'O') {
            has_modifier = true;
            let Some(next) = format_bytes.get(index).copied() else {
                return true;
            };
            directive = next;
            index += 1;
        }
        while matches!(directive, b':' | b'#' | b'-' | b'_' | b'^' | b'0' | b'.')
            || directive.is_ascii_digit()
        {
            has_modifier = true;
            colon_count += usize::from(directive == b':');
            let Some(next) = format_bytes.get(index).copied() else {
                return true;
            };
            directive = next;
            index += 1;
        }
        if matches!(directive, b'f' | b'+') {
            return true;
        }
        if matches!(directive, b'P' | b's') && has_modifier {
            return true;
        }
        if directive == b'Z' && has_modifier {
            return true;
        }
        if directive == b'z'
            && has_modifier
            && !(colon_count > 0 && colon_count <= 3 && colon_count == index - directive_start - 2)
        {
            return true;
        }
        if !b"aAbBcCdDeFgGhHIjklmMnprRsStTuUVwWxXyYZzP%".contains(&directive) {
            return true;
        }
        if has_modifier
            && directive != b'z'
            && !(index - directive_start == 3
                && matches!(format_bytes[directive_start + 1], b'-' | b'_' | b'0'))
        {
            return true;
        }
    }
    false
}

fn parse_datetime_utc(value: &str, format: &str) -> Option<i64> {
    if value.is_empty() || format.is_empty() || value.contains('\0') || format.contains('\0') {
        return None;
    }
    let normalized_format = normalize_datetime_locale_directives(format).ok()?;
    if has_unsupported_datetime_format_directive(&normalized_format) {
        return None;
    }
    let format_bytes = normalized_format.as_bytes();
    let mut index = 0;
    while index < format_bytes.len() {
        if format_bytes[index] != b'%' {
            index += 1;
            continue;
        }
        index += 1;
        let mut directive = *format_bytes.get(index)?;
        index += 1;
        if matches!(directive, b'E' | b'O') {
            directive = *format_bytes.get(index)?;
            index += 1;
        }
        while matches!(directive, b':' | b'#' | b'-' | b'_' | b'^' | b'0' | b'.')
            || directive.is_ascii_digit()
        {
            directive = *format_bytes.get(index)?;
            index += 1;
        }
        // Chrono accepts directives beyond the strftime/get_time contract,
        // including offsets it would otherwise leave unused and fractions
        // that the integer-seconds API cannot preserve.
        if b"zZjUWGgVsP".contains(&directive) || matches!(directive, b'f' | b'+') {
            return None;
        }
    }

    let mut parsed = chrono::format::Parsed::new();
    chrono::format::parse(
        &mut parsed,
        value,
        chrono::format::StrftimeItems::new(&normalized_format),
    )
    .ok()?;
    // Chrono accepts second 60 as a leap second and normalizes it into the
    // following timestamp. The C++ host contract accepts only 0..=59.
    if parsed.second.is_some_and(|second| second > 59) {
        return None;
    }
    if parsed.year.is_none() && parsed.year_div_100.is_none() && parsed.year_mod_100.is_none() {
        parsed.year = Some(1970);
    }
    if parsed.month.is_none() && parsed.ordinal.is_none() {
        parsed.month = Some(1);
    }
    if parsed.day.is_none() && parsed.ordinal.is_none() {
        parsed.day = Some(1);
    }
    if parsed.hour_div_12.is_none() && parsed.hour_mod_12.is_none() {
        parsed.hour_div_12 = Some(0);
        parsed.hour_mod_12 = Some(0);
    }
    if parsed.minute.is_none() {
        parsed.minute = Some(0);
    }
    // std::get_time records weekday directives but the UTC conversion uses
    // only calendar fields, so Chrono must not impose an additional check.
    parsed.weekday = None;
    let datetime = parsed.to_naive_datetime_with_offset(0).ok()?;
    if !(-32767..=32767).contains(&chrono::Datelike::year(&datetime)) {
        return None;
    }
    Some(datetime.and_utc().timestamp())
}

#[cfg(test)]
mod datetime_host_tests {
    use super::{format_datetime_utc, parse_datetime_utc};

    #[test]
    fn utc_format_and_parse_match_the_host_string_boundary() {
        crate::isolate_test!(
            utc_format_and_parse_match_the_host_string_boundary,
            __isolated_body_utc_format_and_parse_match_the_host_string_boundary
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_utc_format_and_parse_match_the_host_string_boundary() {
        assert_eq!(format_datetime_utc(0, "").unwrap(), "");
        assert_eq!(
            format_datetime_utc(0, "%Y-%m-%d %H:%M:%S").unwrap(),
            "1970-01-01 00:00:00"
        );
        assert_eq!(
            format_datetime_utc(1_750_000_000, "%Ec").unwrap(),
            "Sun Jun 15 15:06:40 2025"
        );
        assert_eq!(
            format_datetime_utc(1_750_000_000, "%EY-%Om-%Od").unwrap(),
            "2025-06-15"
        );
        for (format, expected) in [("%-d", "1"), ("%_d", " 1"), ("%0d", "01")] {
            assert_eq!(format_datetime_utc(0, format).unwrap(), expected);
        }
        assert_eq!(
            format_datetime_utc(0, "%Eq").unwrap_err(),
            "UTC date-time format uses an unsupported directive"
        );
        for format in ["%Q", "%^B", "%5Y", "%#d"] {
            assert_eq!(
                format_datetime_utc(0, format).unwrap_err(),
                "UTC date-time format uses an unsupported directive",
                "format {format:?}"
            );
        }
        let chrono_epoch = chrono::DateTime::from_timestamp(0, 0).unwrap();
        assert_eq!(chrono_epoch.format("%f").to_string(), "000000000");
        assert_eq!(chrono_epoch.format("%.3f").to_string(), ".000");
        assert_eq!(chrono_epoch.format("%z").to_string(), "+0000");
        assert_eq!(chrono_epoch.format("%:z").to_string(), "+00:00");
        assert_eq!(
            chrono_epoch.format("%+").to_string(),
            "1970-01-01T00:00:00+00:00"
        );
        for format in ["%f", "%.f", "%.3f", "%+", "%", "%E", "%O", "%5z", "%Ez"] {
            assert_eq!(
                format_datetime_utc(0, format).unwrap_err(),
                "UTC date-time format uses an unsupported directive",
                "format {format:?}"
            );
        }
        for (format, expected) in [("%s", "0"), ("%P", "am")] {
            assert_eq!(format_datetime_utc(0, format).unwrap(), expected);
        }
        assert_eq!(format_datetime_utc(-1, "%s").unwrap(), "-1");
        assert_eq!(format_datetime_utc(-1, "%P").unwrap(), "pm");
        assert_eq!(format_datetime_utc(43_200, "%P").unwrap(), "pm");
        for format in ["%0s", "%^P"] {
            assert_eq!(
                format_datetime_utc(0, format).unwrap_err(),
                "UTC date-time format uses an unsupported directive",
                "format {format:?}"
            );
        }
        for (format, expected) in [
            ("%z", "+0000"),
            ("%:z", "+00:00"),
            ("%::z", "+00:00:00"),
            ("%:::z", "+00"),
            ("%Z", "UTC"),
        ] {
            assert_eq!(format_datetime_utc(0, format).unwrap(), expected);
        }
        assert_eq!(
            parse_datetime_utc("1970-01-01 00:00:00", "%Y-%m-%d %H:%M:%S"),
            Some(0)
        );
        assert_eq!(
            parse_datetime_utc("1969-12-31 23:59:59", "%Y-%m-%d %H:%M:%S"),
            Some(-1)
        );
        assert_eq!(
            parse_datetime_utc("2000-02-29", "%Y-%m-%d"),
            Some(951_782_400)
        );
        assert_eq!(parse_datetime_utc("1971", "%Y"), Some(31_536_000));
        assert_eq!(
            parse_datetime_utc("+32767-01-01", "%Y-%m-%d"),
            Some(971_859_427_200)
        );
        assert_eq!(
            parse_datetime_utc("-32767-01-01", "%Y-%m-%d"),
            Some(-1_096_193_779_200)
        );
        assert_eq!(parse_datetime_utc("+32768-01-01", "%Y-%m-%d"), None);
        assert_eq!(parse_datetime_utc("-32768-01-01", "%Y-%m-%d"), None);
        assert_eq!(
            format_datetime_utc(971_859_427_200, "%Y-%m-%d").unwrap(),
            "+32767-01-01"
        );
        assert_eq!(
            format_datetime_utc(-1_096_193_779_200, "%Y-%m-%d").unwrap(),
            "-32767-01-01"
        );
        assert_eq!(
            format_datetime_utc(971_890_963_200, "%Y-%m-%d").unwrap_err(),
            "UTC timestamp is outside the supported calendar range"
        );
        assert_eq!(
            format_datetime_utc(-1_096_225_401_600, "%Y-%m-%d").unwrap_err(),
            "UTC timestamp is outside the supported calendar range"
        );
        assert_eq!(
            format_datetime_utc(i64::MIN, "%Y").unwrap_err(),
            "UTC timestamp is outside the supported calendar range"
        );
        assert_eq!(
            format_datetime_utc(i64::MAX, "%Y").unwrap_err(),
            "UTC timestamp is outside the supported calendar range"
        );
        assert_eq!(
            format_datetime_utc(i64::MAX, "%Q").unwrap_err(),
            "UTC date-time format uses an unsupported directive"
        );
        assert!(parse_datetime_utc("+32767-01-01", "%Y-%m-%d").is_some());
        assert!(parse_datetime_utc("-32767-01-01", "%Y-%m-%d").is_some());
        assert_eq!(parse_datetime_utc("+32768-01-01", "%Y-%m-%d"), None);
        assert_eq!(parse_datetime_utc("-32768-01-01", "%Y-%m-%d"), None);
        assert_eq!(
            parse_datetime_utc("2025-06-15", "%EY-%Om-%Od"),
            Some(1_749_945_600)
        );
        assert_eq!(parse_datetime_utc("2025", "%Eq"), None);
        assert_eq!(parse_datetime_utc("2025", "%Q"), None);
        assert_eq!(parse_datetime_utc("", "%Y-%m-%d"), None);
        assert_eq!(parse_datetime_utc("2024-01-01", ""), None);
        assert_eq!(parse_datetime_utc("2024-02-30", "%Y-%m-%d"), None);
        assert_eq!(
            parse_datetime_utc("2024-01-01 24:00:00", "%Y-%m-%d %H:%M:%S"),
            None
        );
        assert_eq!(
            parse_datetime_utc("2024-01-01 12:60:00", "%Y-%m-%d %H:%M:%S"),
            None
        );
        assert_eq!(
            parse_datetime_utc("2024-01-01 12:00:60", "%Y-%m-%d %H:%M:%S"),
            None
        );
        assert_eq!(
            parse_datetime_utc("1970-01-01 00:00:00.5", "%Y-%m-%d %H:%M:%S.%f"),
            None
        );
        assert_eq!(
            parse_datetime_utc("1970-01-01 00:00:00.5", "%Y-%m-%d %H:%M:%S%.f"),
            None
        );
        assert_eq!(
            parse_datetime_utc("1970-01-01 00:00:00.500", "%Y-%m-%d %H:%M:%S%.3f"),
            None
        );
        assert_eq!(
            parse_datetime_utc("1970-01-01 00:00:00+09:00", "%Y-%m-%d %H:%M:%S%:z"),
            None
        );
        assert_eq!(
            parse_datetime_utc("1970-01-01 00:00:00+09", "%Y-%m-%d %H:%M:%S%:::z"),
            None
        );
        assert_eq!(parse_datetime_utc("1970-01-01T09:00:00+09:00", "%+"), None);
        assert_eq!(parse_datetime_utc("+0000", "%z"), None);
        assert_eq!(parse_datetime_utc("2024-060", "%Y-%j"), None);
        assert_eq!(parse_datetime_utc("2024-09", "%Y-%U"), None);
        assert_eq!(parse_datetime_utc("2024-09", "%Y-%W"), None);
        assert_eq!(parse_datetime_utc("2024-09-4", "%G-%V-%u"), None);
        assert_eq!(parse_datetime_utc("1970-01-01\0tail", "%Y-%m-%d"), None);
        assert_eq!(parse_datetime_utc("1970-01-01", "%Y-%m-%d\0%H"), None);
        assert_eq!(
            format_datetime_utc(0, "%Y\0-%m").unwrap_err(),
            "UTC date-time format contains NUL"
        );
    }
}

fn call_url(function: HostFunctionId, arguments: &[RuntimeValue]) -> Result<RuntimeValue, String> {
    match (function.ordinal(), arguments) {
        (0, [RuntimeValue::String(query)]) => {
            let pairs = crate::url_runtime::parse_query_pairs(query)
                .into_iter()
                .map(|(name, value)| {
                    RuntimeValue::Array(Arc::new(vec![
                        RuntimeValue::String(Arc::from(name)),
                        RuntimeValue::String(Arc::from(value)),
                    ]))
                })
                .collect::<Vec<_>>();
            Ok(RuntimeValue::Array(Arc::new(pairs)))
        }
        (1, [RuntimeValue::String(segment)]) => {
            Ok(crate::url_runtime::decode_path_segment(segment)
                .map(|value| RuntimeValue::String(Arc::from(value)))
                .unwrap_or(RuntimeValue::Null))
        }
        (0, _) => Err("intrinsic.url.parseQueryPairs expects one string".to_owned()),
        (1, _) => Err("intrinsic.url.decodePathSegment expects one string".to_owned()),
        _ => Err("intrinsic.url function identity is invalid".to_owned()),
    }
}

#[cfg(test)]
mod url_host_query_tests {
    use super::{RuntimeValue, call_url};
    use crate::module_graph::{HostFunctionId, HostModuleId};
    use std::sync::Arc;

    #[test]
    fn query_pairs_materialize_as_ordered_string_pair_arrays() {
        crate::isolate_test!(
            query_pairs_materialize_as_ordered_string_pair_arrays,
            __isolated_body_query_pairs_materialize_as_ordered_string_pair_arrays
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_query_pairs_materialize_as_ordered_string_pair_arrays() {
        let input = [RuntimeValue::String(Arc::from(
            "?a=one&a=two&space=x+y&empty",
        ))];
        let function = HostFunctionId::new(HostModuleId::from_index(0), 0);
        let result = call_url(function, &input);
        let expected = RuntimeValue::Array(Arc::new(vec![
            RuntimeValue::Array(Arc::new(vec![
                RuntimeValue::String(Arc::from("a")),
                RuntimeValue::String(Arc::from("one")),
            ])),
            RuntimeValue::Array(Arc::new(vec![
                RuntimeValue::String(Arc::from("a")),
                RuntimeValue::String(Arc::from("two")),
            ])),
            RuntimeValue::Array(Arc::new(vec![
                RuntimeValue::String(Arc::from("space")),
                RuntimeValue::String(Arc::from("x y")),
            ])),
            RuntimeValue::Array(Arc::new(vec![
                RuntimeValue::String(Arc::from("empty")),
                RuntimeValue::String(Arc::from("")),
            ])),
        ]));

        assert_eq!(result, Ok(expected));
    }
}

#[cfg(test)]
mod json_duplicate_key_tests {
    use super::{RuntimeValue, parse_json, stringify_json};

    #[test]
    fn parsing_keeps_first_key_position_and_last_duplicate_value() {
        crate::isolate_test!(
            parsing_keeps_first_key_position_and_last_duplicate_value,
            __isolated_body_parsing_keeps_first_key_position_and_last_duplicate_value
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parsing_keeps_first_key_position_and_last_duplicate_value() {
        let input = r#"{"dup":1,"middle":0,"dup":2}"#;
        let value = parse_json(input).expect("parse duplicate-key JSON object");
        let RuntimeValue::Object(properties) = &value else {
            panic!("JSON object must remain an object");
        };
        assert_eq!(properties.len(), 2);
        assert_eq!(properties[0].0, "dup");
        assert!(matches!(properties[0].1, RuntimeValue::Integer(2)));
        assert_eq!(properties[1].0, "middle");
        assert!(matches!(properties[1].1, RuntimeValue::Integer(0)));
        assert_eq!(
            stringify_json(&value).expect("stringify parsed object"),
            r#"{"dup":2,"middle":0}"#
        );
    }
}

#[cfg(test)]
mod json_integer_range_tests {
    use super::{RuntimeValue, parse_json, stringify_json};

    #[test]
    fn unsigned_integer_above_i64_max_is_rejected() {
        crate::isolate_test!(
            unsigned_integer_above_i64_max_is_rejected,
            __isolated_body_unsigned_integer_above_i64_max_is_rejected
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_unsigned_integer_above_i64_max_is_rejected() {
        assert!(
            parse_json("9223372036854775808")
                .unwrap_err()
                .contains("outside the VJ signed 64-bit range")
        );

        let negative_zero = parse_json("-0.0").expect("parse negative JSON zero");
        let RuntimeValue::Float(negative_zero) = negative_zero else {
            panic!("fractional JSON number must remain a Float");
        };
        assert_eq!(negative_zero.to_bits(), (-0.0_f64).to_bits());
        assert_eq!(
            stringify_json(&RuntimeValue::Float(negative_zero)).expect("serialize negative zero"),
            "-0.0"
        );

        for (number, expected) in [
            (1e-5, "0.00001"),
            (1e-4, "0.0001"),
            (1e-6, "1e-6"),
            (1e-7, "1e-7"),
            (1e15, "1000000000000000.0"),
            (1.25e15, "1250000000000000.0"),
            (1.234567890123456e15, "1234567890123456.0"),
            (1e16, "1e+16"),
            (1.25e-5, "0.0000125"),
            (1.2345e-5, "0.000012345"),
            (-1.25e-5, "-0.0000125"),
            (1e20, "1e+20"),
            (1e21, "1e+21"),
        ] {
            assert_eq!(
                stringify_json(&RuntimeValue::Float(number)).expect("serialize exponent value"),
                expected
            );
        }
    }
}

#[cfg(test)]
mod json_string_encoding_tests {
    use std::sync::Arc;

    use super::{RuntimeValue, stringify_json};

    #[test]
    fn strings_use_the_shared_json_escape_contract() {
        crate::isolate_test!(
            strings_use_the_shared_json_escape_contract,
            __isolated_body_strings_use_the_shared_json_escape_contract
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_strings_use_the_shared_json_escape_contract() {
        for (value, expected) in [
            ("quote\" slash/ back\\", "\"quote\\\" slash/ back\\\\\""),
            ("\0\u{1}\u{1f}", "\"\\u0000\\u0001\\u001f\""),
            ("\u{8}\u{c}\n\r\t", "\"\\b\\f\\n\\r\\t\""),
            ("café 🚀 \u{2028}\u{2029}", "\"café 🚀 \u{2028}\u{2029}\""),
            ("</script><>&", "\"</script><>&\""),
        ] {
            assert_eq!(
                stringify_json(&RuntimeValue::String(Arc::from(value)))
                    .expect("serialize JSON string"),
                expected
            );
        }
    }
}

#[cfg(test)]
mod typed_json_serialization_tests {
    use std::sync::Arc;

    use crate::module_graph::ModuleId;
    use crate::semantic::DeclarationId;

    use super::{RuntimeValue, stringify_typed_json};

    #[test]
    fn nested_typed_json_serializes_without_changing_order_or_escaping() {
        crate::isolate_test!(
            nested_typed_json_serializes_without_changing_order_or_escaping,
            __isolated_body_nested_typed_json_serializes_without_changing_order_or_escaping
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_nested_typed_json_serializes_without_changing_order_or_escaping() {
        let json_value = DeclarationId {
            module: ModuleId::from_index(1),
            item_index: 0,
        };
        let json_field = DeclarationId {
            module: ModuleId::from_index(1),
            item_index: 1,
        };
        let scalar = |variant, value| RuntimeValue::Enum {
            declaration: json_value,
            variant,
            payload: Arc::from([value]),
        };
        let field = |key: &str, value| RuntimeValue::Struct {
            declaration: json_field,
            type_arguments: Arc::from([]),
            fields: Arc::from([
                ("key".to_owned(), RuntimeValue::String(Arc::from(key))),
                ("value".to_owned(), value),
            ]),
        };
        let value = RuntimeValue::Enum {
            declaration: json_value,
            variant: 6,
            payload: Arc::from([RuntimeValue::Array(Arc::new(vec![
                field(
                    "items",
                    scalar(
                        5,
                        RuntimeValue::Array(Arc::new(vec![
                            RuntimeValue::Enum {
                                declaration: json_value,
                                variant: 0,
                                payload: Arc::from([]),
                            },
                            scalar(1, RuntimeValue::Boolean(true)),
                            scalar(2, RuntimeValue::Integer(-7)),
                            scalar(3, RuntimeValue::Float(1.25)),
                            scalar(4, RuntimeValue::String(Arc::from("quote\"/\\"))),
                        ])),
                    ),
                ),
                field("dup", scalar(2, RuntimeValue::Integer(1))),
                field("dup", scalar(2, RuntimeValue::Integer(2))),
            ]))]),
        };

        assert_eq!(
            stringify_typed_json(&value, json_value, json_field),
            Ok(r#"{"items":[null,true,-7,1.25,"quote\"/\\"],"dup":1,"dup":2}"#.to_owned())
        );
    }
}

#[cfg(test)]
mod json_parse_error_tests {
    use super::parse_json;

    #[test]
    fn malformed_input_returns_invalid_json_error() {
        crate::isolate_test!(
            malformed_input_returns_invalid_json_error,
            __isolated_body_malformed_input_returns_invalid_json_error
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_malformed_input_returns_invalid_json_error() {
        let error = parse_json("{").expect_err("malformed JSON must not become JsonValue::Null");
        assert!(error.starts_with("invalid JSON:"), "{error}");
    }
}

fn module_key(name: &str) -> HostModuleKey {
    HostModuleKey {
        name: name.to_owned(),
        abi_version: ABI_VERSION,
    }
}

fn function(name: &str, parameters: Vec<ExternalType>, result: ExternalType) -> HostFunctionSpec {
    HostFunctionSpec {
        name: name.to_owned(),
        signature: ExternalFunctionSignature { parameters, result },
    }
}

fn builtin(ty: BuiltinType) -> ExternalType {
    ExternalType::Builtin(ty)
}

fn call_io(function: HostFunctionId, arguments: &[RuntimeValue], debug_output: bool) -> Result<RuntimeValue, String> {
    let [RuntimeValue::String(text)] = arguments else {
        return Err("intrinsic.io expects one string".to_owned());
    };
    if debug_output {
        return crate::debugger::program_output(text, function.ordinal())
            .map(|()| RuntimeValue::Null).map_err(|error| error.to_string());
    }
    let result = match function.ordinal() {
        0 => io::stdout().lock().write_all(text.as_bytes()),
        1 => io::stderr().lock().write_all(text.as_bytes()),
        _ => return Err("intrinsic.io function identity is invalid".to_owned()),
    };
    result.map_err(|error| format!("could not write to the standard stream: {error}"))?;
    Ok(RuntimeValue::Null)
}

fn call_gc(function: HostFunctionId, arguments: &[RuntimeValue]) -> Result<RuntimeValue, String> {
    match (function.ordinal(), arguments) {
        (0, [RuntimeValue::Integer(id)]) => Ok(RuntimeValue::Integer(if (1..=21).contains(id) {
            0
        } else {
            -1
        })),
        (0, _) => Err("intrinsic.gc.metric expects one integer".to_owned()),
        (1, []) => Ok(RuntimeValue::String(Arc::from(
            "{\"schema\":\"vj.gc.diagnostic.v1\",\"heapBytes\":0,\"peakHeapBytes\":0,\"liveObjects\":0,\"totalAllocatedBytes\":0,\"totalFreedBytes\":0,\"objectsAllocated\":0,\"objectsFreed\":0,\"gcCycles\":0,\"totalGcTimeUs\":0,\"lastGcTimeUs\":0,\"incrementalSteps\":0,\"incrementalCycles\":0,\"totalIncrementalTimeUs\":0,\"isCollecting\":false,\"allocationRateBytesPerSec\":0,\"rootCount\":0,\"rootStackCount\":0,\"rootGlobalCount\":0,\"rootTempCount\":0,\"rootReturnedCount\":0,\"finalizersInvoked\":0}",
        ))),
        (1, _) => Err("intrinsic.gc.exportReport takes no arguments".to_owned()),
        _ => Err("intrinsic.gc function identity is invalid".to_owned()),
    }
}

fn call_string(
    function: HostFunctionId,
    arguments: &[RuntimeValue],
    context: &HostCallContext<'_>,
) -> Result<RuntimeValue, String> {
    let ordinal = function.ordinal();
    let invalid = || format!("intrinsic.string function {ordinal} received invalid arguments");
    let text = |index: usize| match arguments.get(index) {
        Some(RuntimeValue::String(value)) => Ok(value.as_ref()),
        _ => Err(invalid()),
    };
    let scalar_index = |index: usize| match arguments.get(index) {
        Some(RuntimeValue::Integer(value)) => usize::try_from(*value).map_err(|_| invalid()),
        _ => Err(invalid()),
    };
    let output = match ordinal {
        0 if arguments.len() == 1 => RuntimeValue::Integer(text(0)?.len() as i64),
        1 if arguments.len() == 1 => RuntimeValue::Integer(text(0)?.chars().count() as i64),
        2 if arguments.len() == 3 => {
            let value = text(0)?;
            let start = scalar_index(1)?;
            let end = scalar_index(2)?;
            if start > end {
                return Err("string scalar range start exceeds end".to_owned());
            }
            let mut chars = value.chars();
            let selected = chars
                .by_ref()
                .skip(start)
                .take(end - start)
                .collect::<String>();
            if start > value.chars().count() || end > value.chars().count() {
                return Err("string scalar range is out of bounds".to_owned());
            }
            RuntimeValue::String(Arc::from(selected))
        }
        3 if arguments.len() == 2 => {
            RuntimeValue::String(Arc::from(format!("{}{}", text(0)?, text(1)?)))
        }
        4 if arguments.len() == 1 => RuntimeValue::String(Arc::from(text(0)?.trim())),
        5 if arguments.len() == 1 => RuntimeValue::String(Arc::from(text(0)?.to_lowercase())),
        6 if arguments.len() == 1 => RuntimeValue::String(Arc::from(text(0)?.to_uppercase())),
        7 if arguments.len() == 2 => RuntimeValue::Boolean(text(0)?.contains(text(1)?)),
        8 if arguments.len() == 2 => RuntimeValue::Boolean(text(0)?.starts_with(text(1)?)),
        9 if arguments.len() == 2 => RuntimeValue::Boolean(text(0)?.ends_with(text(1)?)),
        10 if arguments.len() == 2 => {
            let haystack = text(0)?;
            let needle = text(1)?;
            let byte_index = haystack
                .find(needle)
                .map_or(-1, |offset| haystack[..offset].chars().count() as i64);
            RuntimeValue::Integer(byte_index)
        }
        11 if arguments.len() == 3 => {
            RuntimeValue::String(Arc::from(text(0)?.replace(text(1)?, text(2)?)))
        }
        12 if arguments.len() == 2 => {
            let delimiter = text(1)?;
            if delimiter.is_empty() {
                RuntimeValue::Array(Arc::new(
                    text(0)?
                        .chars()
                        .map(|scalar| RuntimeValue::String(Arc::from(scalar.to_string())))
                        .collect::<Vec<_>>(),
                ))
            } else {
                RuntimeValue::Array(Arc::new(
                    text(0)?
                        .split(delimiter)
                        .map(|part| RuntimeValue::String(Arc::from(part)))
                        .collect::<Vec<_>>(),
                ))
            }
        }
        13 if arguments.len() == 1 => match arguments.first() {
            Some(RuntimeValue::Integer(value)) => {
                RuntimeValue::String(Arc::from(value.to_string()))
            }
            _ => return Err(invalid()),
        },
        14 if arguments.len() == 1 => {
            let Some(RuntimeValue::Array(parts)) = arguments.first() else {
                return Err(invalid());
            };
            let mut total = 0usize;
            let mut borrowed = Vec::with_capacity(parts.len());
            for part in parts.iter() {
                let RuntimeValue::String(part) = part else {
                    return Err(invalid());
                };
                total = total
                    .checked_add(part.len())
                    .ok_or_else(|| "string concat-parts length overflows".to_owned())?;
                borrowed.push(part.as_ref());
            }
            let mut joined = String::new();
            joined
                .try_reserve_exact(total)
                .map_err(|_| "string concat-parts allocation failed".to_owned())?;
            for part in borrowed {
                joined.push_str(part);
            }
            RuntimeValue::String(Arc::from(joined))
        }
        15 if arguments.len() == 3 => {
            let haystack = text(0)?;
            let needle = text(1)?;
            let start = match arguments.get(2) {
                Some(RuntimeValue::Integer(value)) => usize::try_from(*value)
                    .map_err(|_| "string index start is negative".to_owned())?,
                _ => return Err(invalid()),
            };
            let mut scalar_count = 0usize;
            let mut byte_start = None;
            for (byte, _) in haystack.char_indices() {
                if scalar_count == start {
                    byte_start = Some(byte);
                    break;
                }
                scalar_count += 1;
            }
            let byte_start = byte_start
                .or_else(|| (scalar_count == start).then_some(haystack.len()))
                .ok_or_else(|| "string scalar index is out of bounds".to_owned())?;
            let found = haystack[byte_start..]
                .find(needle)
                .map(|offset| byte_start + offset);
            RuntimeValue::Integer(found.map_or(-1, |byte| haystack[..byte].chars().count() as i64))
        }
        16 if arguments.len() == 2 => {
            let value = text(0)?;
            let allowed = text(1)?;
            RuntimeValue::Boolean(
                value
                    .bytes()
                    .all(|byte| byte.is_ascii() && allowed.as_bytes().contains(&byte)),
            )
        }
        17 if arguments.len() == 1 => RuntimeValue::String(Arc::from(context.callable_name(&arguments[0]))),
        _ => return Err(invalid()),
    };
    Ok(output)
}

fn call_bytes(
    function: HostFunctionId,
    arguments: &[RuntimeValue],
) -> Result<RuntimeValue, String> {
    use bytes::Bytes;

    let invalid = || {
        format!(
            "intrinsic.bytes function {} received invalid arguments",
            function.ordinal()
        )
    };
    let bytes = |index: usize| match arguments.get(index) {
        Some(RuntimeValue::Bytes(value)) => Ok(value),
        _ => Err(invalid()),
    };
    let index = |index: usize| match arguments.get(index) {
        Some(RuntimeValue::Integer(value)) => usize::try_from(*value).map_err(|_| invalid()),
        _ => Err(invalid()),
    };
    let output = match (function.ordinal(), arguments) {
        (0, [RuntimeValue::String(value)]) => {
            RuntimeValue::Bytes(Bytes::copy_from_slice(value.as_bytes()))
        }
        (1, [RuntimeValue::Bytes(value)]) => RuntimeValue::Integer(
            i64::try_from(value.len())
                .map_err(|_| "byte length exceeds VJ integer range".to_owned())?,
        ),
        (2, [RuntimeValue::Bytes(value), RuntimeValue::Integer(_)]) => {
            let position = match arguments.get(1) {
                Some(RuntimeValue::Integer(value)) => *value,
                _ => unreachable!(),
            };
            usize::try_from(position)
                .ok()
                .and_then(|position| value.get(position))
                .map_or(RuntimeValue::Null, |byte| {
                    RuntimeValue::Integer(i64::from(*byte))
                })
        }
        (
            3,
            [
                RuntimeValue::Bytes(_),
                RuntimeValue::Integer(_),
                RuntimeValue::Integer(_),
            ],
        ) => {
            let value = bytes(0)?;
            let start = index(1)?;
            let end = index(2)?;
            if start > end || end > value.len() {
                return Err("byte slice range is out of bounds".to_owned());
            }
            RuntimeValue::Bytes(value.slice(start..end))
        }
        (4, [RuntimeValue::Bytes(value), RuntimeValue::Bytes(prefix)]) => {
            RuntimeValue::Boolean(value.starts_with(prefix))
        }
        (5, [RuntimeValue::Bytes(value), RuntimeValue::Bytes(needle)]) => RuntimeValue::Boolean(
            value
                .windows(needle.len().max(1))
                .any(|window| window == needle.as_ref())
                || needle.is_empty(),
        ),
        (6, [RuntimeValue::Bytes(value), RuntimeValue::String(needle)]) => {
            RuntimeValue::Boolean(contains_ascii_ignore_case(value, needle.as_bytes()))
        }
        _ => return Err(invalid()),
    };
    Ok(output)
}

fn contains_ascii_ignore_case(value: &[u8], needle: &[u8]) -> bool {
    if needle.is_empty() {
        return true;
    }
    if needle.len() > value.len() {
        return false;
    }
    let fold = |byte: u8| {
        if byte.is_ascii_uppercase() {
            byte + (b'a' - b'A')
        } else {
            byte
        }
    };
    value.windows(needle.len()).any(|window| {
        window
            .iter()
            .zip(needle)
            .all(|(left, right)| fold(*left) == fold(*right))
    })
}

fn call_json(
    function: HostFunctionId,
    arguments: &[RuntimeValue],
    json_value: crate::semantic::DeclarationId,
    json_field: crate::semantic::DeclarationId,
) -> Result<RuntimeValue, String> {
    match (function.ordinal(), arguments) {
        (0, [RuntimeValue::String(text)]) => parse_json(text),
        (1, [value]) => stringify_json(value).map(|text| RuntimeValue::String(Arc::from(text))),
        (2, [RuntimeValue::String(text)]) => Ok(RuntimeValue::Boolean(is_valid_json(text))),
        (3, [RuntimeValue::String(text)]) => {
            let value = parse_json(text)?;
            dynamic_to_json_value(value, json_value, json_field)
        }
        (4, [value]) => stringify_typed_json(value, json_value, json_field)
            .map(|text| RuntimeValue::String(Arc::from(text))),
        (5, [value]) => Ok(RuntimeValue::String(Arc::from(match value {
            RuntimeValue::Null => "null",
            RuntimeValue::Undefined => "undefined",
            RuntimeValue::Boolean(_) => "bool",
            RuntimeValue::Integer(_) => "int",
            RuntimeValue::Float(_) => "float",
            RuntimeValue::String(_) => "string",
            RuntimeValue::Array(_) => "array",
            RuntimeValue::Object(_) | RuntimeValue::Struct { .. } => "object",
            RuntimeValue::Enum { declaration, .. } if *declaration == json_value => "json",
            _ => "unknown",
        }))),
        (6, [RuntimeValue::String(text)]) => Ok(RuntimeValue::String(Arc::clone(text))),
        (6, [value @ RuntimeValue::Enum { declaration, payload, variant, .. }])
            if *declaration == json_value =>
        {
            if let (4, [RuntimeValue::String(text)]) = (*variant, payload.as_ref()) {
                Ok(RuntimeValue::String(Arc::clone(text)))
            } else {
                stringify_typed_json(value, json_value, json_field)
                    .map(|text| RuntimeValue::String(Arc::from(text)))
            }
        }
        (6, [value]) => stringify_json(value).map(|text| RuntimeValue::String(Arc::from(text))),
        (0, _) => Err("intrinsic.json.parseJson expects one string".to_owned()),
        (1, _) => Err("intrinsic.json.stringifyJson expects one value".to_owned()),
        (2, _) => Err("intrinsic.json.isValidJson expects one string".to_owned()),
        (3, _) => Err("intrinsic.json.parseJsonValue expects one string".to_owned()),
        (4, _) => Err("intrinsic.json.stringifyJsonValue expects one JsonValue".to_owned()),
        _ => Err("intrinsic.json function identity is invalid".to_owned()),
    }
}

fn dynamic_to_json_value(
    value: RuntimeValue,
    json_value: crate::semantic::DeclarationId,
    json_field: crate::semantic::DeclarationId,
) -> Result<RuntimeValue, String> {
    let (variant, payload) = match value {
        RuntimeValue::Null | RuntimeValue::Undefined => (0, Vec::new()),
        RuntimeValue::Boolean(value) => (1, vec![RuntimeValue::Boolean(value)]),
        RuntimeValue::Integer(value) => (2, vec![RuntimeValue::Integer(value)]),
        RuntimeValue::Float(value) => (3, vec![RuntimeValue::Float(value)]),
        RuntimeValue::String(value) => (4, vec![RuntimeValue::String(value)]),
        RuntimeValue::Array(values) => {
            let values = values
                .iter()
                .cloned()
                .map(|value| dynamic_to_json_value(value, json_value, json_field))
                .collect::<Result<Vec<_>, _>>()?;
            (5, vec![RuntimeValue::Array(Arc::new(values))])
        }
        RuntimeValue::Object(properties) => {
            let fields = properties
                .iter()
                .map(|(key, value)| {
                    Ok(RuntimeValue::Struct {
                        declaration: json_field,
                        type_arguments: Arc::from([]),
                        fields: Arc::from([
                            (
                                "key".to_owned(),
                                RuntimeValue::String(Arc::from(key.as_str())),
                            ),
                            (
                                "value".to_owned(),
                                dynamic_to_json_value(value.clone(), json_value, json_field)?,
                            ),
                        ]),
                    })
                })
                .collect::<Result<Vec<_>, String>>()?;
            (6, vec![RuntimeValue::Array(Arc::new(fields))])
        }
        _ => return Err("JSON parser produced a non-JSON runtime value".to_owned()),
    };
    Ok(RuntimeValue::Enum {
        declaration: json_value,
        variant,
        payload: Arc::from(payload),
    })
}

fn stringify_typed_json(
    value: &RuntimeValue,
    json_value: crate::semantic::DeclarationId,
    json_field: crate::semantic::DeclarationId,
) -> Result<String, String> {
    let mut output = String::new();
    write_typed_json(value, json_value, json_field, &mut output, 0)?;
    Ok(output)
}

fn write_typed_json(
    value: &RuntimeValue,
    json_value: crate::semantic::DeclarationId,
    json_field: crate::semantic::DeclarationId,
    output: &mut String,
    depth: usize,
) -> Result<(), String> {
    if depth > 512 {
        return Err("JsonValue nesting exceeds the serialization depth limit".to_owned());
    }
    let RuntimeValue::Enum {
        declaration,
        variant,
        payload,
    } = value
    else {
        return Err("value is not a JsonValue enum".to_owned());
    };
    if *declaration != json_value {
        return Err("value belongs to a different nominal enum".to_owned());
    }
    match (*variant, payload.as_ref()) {
        (0, []) => output.push_str("null"),
        (1, [value @ RuntimeValue::Boolean(_)])
        | (2, [value @ RuntimeValue::Integer(_)])
        | (3, [value @ RuntimeValue::Float(_)])
        | (4, [value @ RuntimeValue::String(_)]) => write_json(value, output)?,
        (5, [RuntimeValue::Array(values)]) => {
            output.push('[');
            for (index, value) in values.iter().enumerate() {
                if index != 0 {
                    output.push(',');
                }
                write_typed_json(value, json_value, json_field, output, depth + 1)?;
            }
            output.push(']');
        }
        (6, [RuntimeValue::Array(fields)]) => {
            output.push('{');
            for (index, field) in fields.iter().enumerate() {
                if index != 0 {
                    output.push(',');
                }
                let (key, field_value) = typed_json_field(field, json_field)?;
                write_json_string(key, output);
                output.push(':');
                write_typed_json(field_value, json_value, json_field, output, depth + 1)?;
            }
            output.push('}');
        }
        _ => return Err("JsonValue variant payload does not match its declaration".to_owned()),
    }
    Ok(())
}

fn typed_json_field(
    field: &RuntimeValue,
    json_field: crate::semantic::DeclarationId,
) -> Result<(&str, &RuntimeValue), String> {
    let fields = match field {
        RuntimeValue::Struct {
            declaration,
            fields,
            ..
        } if *declaration == json_field => fields.as_ref(),
        RuntimeValue::Object(fields) => fields.as_ref(),
        RuntimeValue::Struct { .. } => {
            return Err("JsonValue.Object contains a struct other than JsonField".to_owned());
        }
        _ => return Err("JsonValue.Object contains a non-JsonField value".to_owned()),
    };
    if fields.len() != 2 {
        return Err("JsonField must contain exactly key and value fields".to_owned());
    }
    let key = fields
        .iter()
        .find_map(|(name, value)| (name == "key").then_some(value));
    let value = fields
        .iter()
        .find_map(|(name, value)| (name == "value").then_some(value));
    let (Some(RuntimeValue::String(key)), Some(value)) = (key, value) else {
        return Err("JsonField fields do not match the JSON host ABI".to_owned());
    };
    Ok((key, value))
}

fn parse_json(text: &str) -> Result<RuntimeValue, String> {
    let mut deserializer = serde_json::Deserializer::from_str(text);
    let RuntimeJson(value) = RuntimeJson::deserialize(&mut deserializer)
        .map_err(|error| format!("invalid JSON: {error}"))?;
    deserializer
        .end()
        .map_err(|error| format!("invalid JSON: {error}"))?;
    Ok(value)
}

fn is_valid_json(text: &str) -> bool {
    let mut deserializer = serde_json::Deserializer::from_str(text);
    if serde::de::IgnoredAny::deserialize(&mut deserializer).is_err() {
        return false;
    }
    deserializer.end().is_ok()
}

fn stringify_json(value: &RuntimeValue) -> Result<String, String> {
    let mut output = String::new();
    write_json(value, &mut output)?;
    Ok(output)
}

fn write_json(value: &RuntimeValue, output: &mut String) -> Result<(), String> {
    match value {
        RuntimeValue::Null | RuntimeValue::Undefined => output.push_str("null"),
        RuntimeValue::Boolean(value) => output.push_str(if *value { "true" } else { "false" }),
        RuntimeValue::Integer(value) => {
            write!(output, "{value}").expect("String write cannot fail")
        }
        RuntimeValue::Float(value) if value.is_finite() => {
            output.push_str(
                &serde_json::to_string(value)
                    .map_err(|error| format!("could not encode JSON number: {error}"))?,
            );
        }
        RuntimeValue::Float(_) => return Err("JSON cannot represent a non-finite float".to_owned()),
        RuntimeValue::Bytes(_) => return Err("JSON cannot represent a byte buffer".to_owned()),
        RuntimeValue::String(value) => write_json_string(value, output),
        RuntimeValue::Array(values) => {
            output.push('[');
            for (index, value) in values.iter().enumerate() {
                if index != 0 {
                    output.push(',');
                }
                write_json(value, output)?;
            }
            output.push(']');
        }
        RuntimeValue::Object(properties) | RuntimeValue::Struct { fields: properties, .. } => {
            output.push('{');
            for (index, (key, value)) in properties.iter().enumerate() {
                if index != 0 {
                    output.push(',');
                }
                write_json_string(key, output);
                output.push(':');
                write_json(value, output)?;
            }
            output.push('}');
        }
        RuntimeValue::Enum { .. }
        | RuntimeValue::EnumConstructor { .. }
        | RuntimeValue::HttpRouteIndex(_)
        | RuntimeValue::Function(_)
        | RuntimeValue::Closure(_)
        | RuntimeValue::Cell(_)
        | RuntimeValue::HostCallable(_)
        | RuntimeValue::Task(_) => {
            return Err("value is not representable as JSON".to_owned());
        }
    }
    Ok(())
}

fn write_json_string(value: &str, output: &mut String) {
    output.push('"');
    let mut unescaped_start = 0;
    for (index, character) in value.char_indices() {
        let escaped = match character {
            '"' => Some("\\\""),
            '\\' => Some("\\\\"),
            '\u{0008}' => Some("\\b"),
            '\u{000c}' => Some("\\f"),
            '\n' => Some("\\n"),
            '\r' => Some("\\r"),
            '\t' => Some("\\t"),
            character if character <= '\u{001f}' => {
                output.push_str(&value[unescaped_start..index]);
                output.push_str("\\u00");
                const HEX: &[u8; 16] = b"0123456789abcdef";
                output.push(HEX[((character as u8) >> 4) as usize] as char);
                output.push(HEX[(character as u8 & 0x0f) as usize] as char);
                unescaped_start = index + character.len_utf8();
                None
            }
            _ => None,
        };
        if let Some(escaped) = escaped {
            output.push_str(&value[unescaped_start..index]);
            output.push_str(escaped);
            unescaped_start = index + character.len_utf8();
        }
    }
    output.push_str(&value[unescaped_start..]);
    output.push('"');
}

struct RuntimeJson(RuntimeValue);

impl<'de> Deserialize<'de> for RuntimeJson {
    fn deserialize<D>(deserializer: D) -> Result<Self, D::Error>
    where
        D: Deserializer<'de>,
    {
        deserializer.deserialize_any(RuntimeJsonVisitor)
    }
}

struct RuntimeJsonVisitor;

impl<'de> Visitor<'de> for RuntimeJsonVisitor {
    type Value = RuntimeJson;

    fn expecting(&self, formatter: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        formatter.write_str("a JSON value representable by the VJ runtime")
    }

    fn visit_unit<E>(self) -> Result<Self::Value, E>
    where
        E: serde::de::Error,
    {
        Ok(RuntimeJson(RuntimeValue::Null))
    }

    fn visit_none<E>(self) -> Result<Self::Value, E>
    where
        E: serde::de::Error,
    {
        self.visit_unit()
    }

    fn visit_bool<E>(self, value: bool) -> Result<Self::Value, E> {
        Ok(RuntimeJson(RuntimeValue::Boolean(value)))
    }

    fn visit_i64<E>(self, value: i64) -> Result<Self::Value, E> {
        Ok(RuntimeJson(RuntimeValue::Integer(value)))
    }

    fn visit_u64<E>(self, value: u64) -> Result<Self::Value, E>
    where
        E: serde::de::Error,
    {
        match i64::try_from(value) {
            Ok(integer) => Ok(RuntimeJson(RuntimeValue::Integer(integer))),
            Err(_) => Err(E::custom("integer is outside the VJ signed 64-bit range")),
        }
    }

    fn visit_f64<E>(self, value: f64) -> Result<Self::Value, E>
    where
        E: serde::de::Error,
    {
        if !value.is_finite() {
            return Err(E::custom("number is outside the VJ finite float range"));
        }
        Ok(RuntimeJson(RuntimeValue::Float(value)))
    }

    fn visit_str<E>(self, value: &str) -> Result<Self::Value, E> {
        Ok(RuntimeJson(RuntimeValue::String(Arc::from(value))))
    }

    fn visit_string<E>(self, value: String) -> Result<Self::Value, E> {
        Ok(RuntimeJson(RuntimeValue::String(Arc::from(value))))
    }

    fn visit_seq<A>(self, mut sequence: A) -> Result<Self::Value, A::Error>
    where
        A: SeqAccess<'de>,
    {
        let mut values = Vec::with_capacity(sequence.size_hint().unwrap_or(0));
        while let Some(RuntimeJson(value)) = sequence.next_element()? {
            values.push(value);
        }
        Ok(RuntimeJson(RuntimeValue::Array(Arc::new(values))))
    }

    fn visit_map<A>(self, mut object: A) -> Result<Self::Value, A::Error>
    where
        A: MapAccess<'de>,
    {
        let mut properties = Vec::<(String, RuntimeValue)>::new();
        while let Some((key, RuntimeJson(value))) = object.next_entry::<String, RuntimeJson>()? {
            if let Some((_, existing)) = properties.iter_mut().find(|(name, _)| name == &key) {
                *existing = value;
            } else {
                properties.push((key, value));
            }
        }
        Ok(RuntimeJson(RuntimeValue::Object(Arc::from(properties))))
    }
}

#[cfg(test)]
mod crypto_host_tests {
    #[test]
    fn hmac_sha256_matches_rfc_4231_test_case_one() {
        crate::isolate_test!(
            hmac_sha256_matches_rfc_4231_test_case_one,
            __isolated_body_hmac_sha256_matches_rfc_4231_test_case_one
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_hmac_sha256_matches_rfc_4231_test_case_one() {
        let key = [0x0b; 20];
        let message = b"Hi There";
        let tag = super::hmac_sha256_bytes(&key, message);
        assert_eq!(
            super::hex_encode(&tag),
            "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"
        );
    }
}
