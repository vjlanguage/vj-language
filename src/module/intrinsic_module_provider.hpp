#ifndef VJ_INTRINSIC_MODULE_PROVIDER_HPP
#define VJ_INTRINSIC_MODULE_PROVIDER_HPP

#include "vj/compiler_host_identity.hpp"
#include <cstring>

// C++ frontend-owned source modules for compiler-provided facilities. These
// modules participate in the normal parser, semantic checker, module cache,
// and IR linker. They are not filesystem aliases and do not bypass checking.
struct VJIntrinsicModuleSource {
    const char* import_path;
    const char* virtual_path;
    const char* builtin_owner_module;
    const char* source;
    size_t source_length;
    // Compiler-owned exports.  These identities are the authority for the
    // future body-complete intrinsic package; wrapper source is only a
    // migration verifier and is never allowed to redefine the ABI.
    const struct VJIntrinsicFunction* functions = nullptr;
    size_t function_count = 0;
};

struct VJIntrinsicFunction {
    const char* name;
    VJCompilerHostIdentity identity;
};

inline const VJIntrinsicModuleSource* vj_intrinsic_module_sources(size_t* count) {
#ifdef VJ_CPP_PRODUCT_EXECUTION
    static constexpr char io_source[] =
        "export func writeStdout(text: string) -> void { _vjWriteStdout(text); }\n"
        "export func writeStderr(text: string) -> void { _vjWriteStderr(text); }\n";
#else
    static constexpr char io_source[] =
        "export func writeStdout(text: string) -> void { print(text); }\n";
#endif
    static constexpr char task_source[] =
        "export func closeTask(value: any) -> bool { return vj_native_task_close(value); }\n";
#ifdef VJ_CPP_PRODUCT_EXECUTION
    static constexpr char process_source[] =
        "import { ChildProcess, ReadResult } from \"std.processTypes\";\n"
        "export func registerUncaughtException(handler: func(any, string) -> void) -> bool { return _vjProcessOnUncaughtException(handler); }\n"
        "export func spawn(executable: string, arguments: [string], workingDirectory: string) -> ChildProcess { return _vjProcessSpawn(executable, arguments, workingDirectory); }\n"
        "export func readStdout(child: ChildProcess, maxBytes: int) -> Task<ReadResult> { return _vjProcessReadStdout(child, maxBytes); }\n"
        "export func readStderr(child: ChildProcess, maxBytes: int) -> Task<ReadResult> { return _vjProcessReadStderr(child, maxBytes); }\n"
        "export func writeStdin(child: ChildProcess, data: Bytes) -> Task<void> { return _vjProcessWriteStdin(child, data); }\n"
        "export func closeStdin(child: ChildProcess) -> Task<void> { return _vjProcessCloseStdin(child); }\n"
        "export func wait(child: ChildProcess) -> Task<int> { return _vjProcessWait(child); }\n"
        "export func close(child: ChildProcess) -> bool { return _vjProcessClose(child); }\n";
    static constexpr char node_types_source[] =
        "import { Value } from \"std.nodeTypesTypes\";\n"
        "export func getProperty(value: Value, key: Value) -> Value { return _vjNodeValueGetProperty(value, key); }\n"
        "export func callMethod(receiver: Value, key: Value, args: Value) -> Value { return _vjNodeValueCallMethod(receiver, key, args); }\n"
        "export func callFunction(callback: Value, args: Value) -> Value { return _vjNodeValueCallFunction(callback, args); }\n"
        "export func toString(value: Value) -> string { return _vjNodeValueToString(value); }\n"
        "export func fromJson(value: string) -> Value { return _vjNodeValueFromJson(value); }\n"
        "export func setProperty(receiver: Value, key: Value, value: Value) -> Value { return _vjNodeValueSetProperty(receiver, key, value); }\n"
        "export func createDictionary() -> Value { return _vjNodeValueCreateDictionary(); }\n"
        "export func isObject(value: Value) -> Value { return _vjNodeValueIsObject(value); }\n"
        "export func copyProperties(target: Value, source: Value) -> Value { return _vjNodeValueCopyProperties(target, source); }\n"
        "export func loadViewEngine(moduleName: string) -> Value { return _vjNodeValueLoadViewEngine(moduleName); }\n"
        "export func callFunctionWithCallback(callback: Value, args: Value) -> Value { return _vjNodeValueCallFunctionWithCallback(callback, args); }\n"
        "export func stringify(value: Value) -> string { return _vjNodeValueJSONStringify(value); }\n"
        "export func typeOf(value: Value) -> string { return _vjNodeValueTypeOf(value); }\n"
        "export func logError(value: Value) -> Value { return _vjNodeValueLogError(value); }\n"
        "export func truncateNumber(value: Value) -> Value { return _vjNodeValueTruncateNumber(value); }\n";
    static constexpr char env_source[] =
        "export func getEnvironmentVariable(name: string) -> string { return _vjEnvironmentGet(name); }\n"
        "export func lookupEnvironmentVariable(name: string) -> string? { return _vjEnvironmentLookup(name); }\n"
        "export func setEnvironmentVariable(name: string, value: string) -> void { _vjEnvironmentSet(name, value); }\n"
        "export func removeEnvironmentVariable(name: string) -> bool { return _vjEnvironmentRemove(name); }\n"
        "export func environmentGeneration() -> int { return _vjEnvironmentGeneration(); }\n";
#endif
#ifdef VJ_CPP_PRODUCT_EXECUTION
    static constexpr char url_source[] =
        "export func parseQueryPairs(query: string) -> [[string]] { return _vjUrlParseQueryPairs(query); }\n"
        "export func decodePathSegment(segment: string) -> string? { return _vjUrlDecodePathSegment(segment); }\n";
    static constexpr char http_source[] =
        "import { RateLimitDecision, ServerConfig, Handler, LiveHandler, ServerHandle, ServerAddress, ShutdownResult, ResponseHandle, RequestBodyStream, TransferResult, Response, Header } from \"std.httpTypes\";\n"
        "import { Value } from \"std.nodeTypesTypes\";\n"
        "export func serveHttp(config: ServerConfig, handler: Handler) -> Task<void> { return _vjHttpServe(config, handler); }\n"
        "export func listenHttp(config: ServerConfig, handler: Handler) -> Task<ServerHandle> { return _vjHttpListen(config, handler); }\n"
        "export func listenHttpNodeTargets(config: ServerConfig, handler: Handler) -> Task<ServerHandle> { return _vjHttpListenNodeTargets(config, handler); }\n"
        "export func listenHttpLiveNodeTargets(config: ServerConfig, handler: LiveHandler) -> Task<ServerHandle> { return _vjHttpListenLiveNodeTargets(config, handler); }\n"
        "export func liveWriteHead(response: ResponseHandle, status: int, headers: [Header]) -> bool { return _vjHttpLiveWriteHead(response, status, headers); }\n"
        "export func liveWrite(response: ResponseHandle, bytes: Bytes) -> bool { return _vjHttpLiveWrite(response, bytes); }\n"
        "export func liveEnd(response: ResponseHandle, bytes: Bytes) -> bool { return _vjHttpLiveEnd(response, bytes); }\n"
        "export func liveEndWithCallback(response: ResponseHandle, bytes: Bytes) -> Task<Value?> { return _vjHttpLiveEndWithCallback(response, bytes); }\n"
        "export func liveEndWithHeadAndCallback(response: ResponseHandle, status: int, headers: [Header], bytes: Bytes) -> Task<Value?> { return _vjHttpLiveEndWithHeadAndCallback(response, status, headers, bytes); }\n"
        "export func liveHeadersSent(response: ResponseHandle) -> bool { return _vjHttpLiveHeadersSent(response); }\n"
        "export func liveDestroy(response: ResponseHandle) -> void { _vjHttpLiveDestroy(response); }\n"
        "export func liveSendFile(response: ResponseHandle, file: Response) -> Task<TransferResult> { return _vjHttpLiveSendFile(response, file); }\n"
        "export func liveSend(response: ResponseHandle, status: int, headers: [Header], bytes: Bytes) -> bool { return _vjHttpLiveSend(response, status, headers, bytes); }\n"
        "export func liveWriteInformation(response: ResponseHandle, status: int, headers: [Header]) -> Task<void> { return _vjHttpLiveWriteInformation(response, status, headers); }\n"
        "export func liveAddTrailers(response: ResponseHandle, headers: [Header]) -> bool { return _vjHttpLiveAddTrailers(response, headers); }\n"
        "export func liveNext(response: ResponseHandle) -> bool { return _vjHttpLiveNext(response); }\n"
        "export func liveNextWithHeaders(response: ResponseHandle, status: int, headers: [Header]) -> bool { return _vjHttpLiveNextWithHeaders(response, status, headers); }\n"
        "export func liveNextWithError(response: ResponseHandle, responseStatus: int, headers: [Header], errorStatus: int, message: string) -> bool { return _vjHttpLiveNextWithError(response, responseStatus, headers, errorStatus, message); }\n"
        "export func liveWaitDrain(response: ResponseHandle) -> Task<void> { return _vjHttpLiveWaitDrain(response); }\n"
        "export func requestBodyChunk(stream: RequestBodyStream) -> Task<Bytes> { return _vjHttpRequestBodyRead(stream); }\n"
        "export func requestBody(stream: RequestBodyStream) -> Task<Bytes> { return _vjHttpRequestBodyCollect(stream); }\n"
        "export func requestBodyTrailers(stream: RequestBodyStream) -> [string] { return _vjHttpRequestBodyTrailers(stream); }\n"
        "export func serverAddress(server: ServerHandle) -> ServerAddress? { return _vjHttpServerAddress(server); }\n"
        "export func closeServer(server: ServerHandle, deadlineMilliseconds: int) -> Task<ShutdownResult> { return _vjHttpServerClose(server, deadlineMilliseconds); }\n"
        "export func serverTimeout(server: ServerHandle, key: int, milliseconds: int) -> bool { return _vjHttpServerTimeout(server, key, milliseconds); }\n"
        "export func socketRead(server: ServerHandle, id: int) -> Bytes { return _vjHttpSocketRead(server, id); }\n"
        "export func socketWrite(server: ServerHandle, id: int, bytes: Bytes, finish: bool) -> bool { return _vjHttpSocketWrite(server, id, bytes, finish); }\n"
        "export func socketControl(server: ServerHandle, id: int, key: int, value: int) -> int { return _vjHttpSocketControl(server, id, key, value); }\n"
        "export func serverDisconnect(server: ServerHandle, target: int) -> bool { return _vjHttpServerDisconnect(server, target); }\n"
        "export func serverEvent(server: ServerHandle) -> Task<int> { return _vjHttpServerEvent(server); }\n"
        "export func serverClosed(server: ServerHandle) -> Task<ShutdownResult> { return _vjHttpServerClosed(server); }\n"
        "export func rateLimitConsume(scope: string, remoteAddress: string, windowMilliseconds: int, maximum: int) -> RateLimitDecision { return _vjHttpRateLimitConsume(scope, remoteAddress, windowMilliseconds, maximum); }\n";
    static constexpr char markdown_source[] =
        "export func renderHtml(source: string) -> string { return _vjMarkdownRenderHtml(source); }\n";
    static constexpr char http_router_source[] =
        "import { RouteIndex } from \"std.httpRouterTypes\";\n"
        "export func compileRoutes(methods: [string], patterns: [string]) -> RouteIndex { return _vjHttpRouteCompile(methods, patterns); }\n"
        "export func matchRoute(index: RouteIndex, method: string, path: string) -> int { return _vjHttpRouteMatch(index, method, path); }\n"
        "export func resolveRoute(index: RouteIndex, method: string, path: string) -> int { return _vjHttpRouteResolve(index, method, path); }\n";
    static constexpr char regexp_source[] =
        "import { RegExp, RegExpMatch, RegExpCompilation } from \"std.regexpTypes\";\n"
        "export func compile(source: string, flags: string) -> RegExpCompilation { return _vjRegExpCompile(source, flags); }\n"
        "export func exec(expression: RegExp, input: string) -> RegExpMatch? { return _vjRegExpExec(expression, input); }\n"
        "export func lastIndex(expression: RegExp) -> int { return _vjRegExpLastIndex(expression); }\n"
        "export func setLastIndex(expression: RegExp, index: int) -> void { _vjRegExpSetLastIndex(expression, index); }\n"
        "export func source(expression: RegExp) -> string { return _vjRegExpSource(expression); }\n"
        "export func flags(expression: RegExp) -> string { return _vjRegExpFlags(expression); }\n";
    static constexpr char datetime_source[] =
        "export func formatUtc(unixSeconds: int, format: string) -> string { return _vjDatetimeFormatUtc(unixSeconds, format); }\n"
        "export func parseUtc(value: string, format: string) -> int? { return _vjDatetimeParseUtc(value, format); }\n";
    static constexpr char json_source[] =
        "import { JsonValue, JsonObject } from \"std.jsonValue\";\n"
        "export func isValidJson(text: string) -> bool { return _vjJsonIsValid(text); }\n"
        "export func parseJson(text: string) -> any { return _vjJsonParse(text); }\n"
        "export func stringifyJson(value: any) -> string { return _vjJsonStringify(value); }\n"
        "export func valueType(value: any) -> string { return _json_value_type(value); }\n"
        "export func parseJsonValue(text: string) -> JsonValue { return _vjJsonParseValue(text); }\n"
        "export func stringifyJsonValue(value: JsonValue) -> string { return _vjJsonStringifyValue(value); }\n"
        "export func createJsonObject() -> JsonObject { return _vjJsonObjectCreate(); }\n"
        "export func setJsonObject(value: any, key: string, child: any) -> bool { return _vjJsonObjectSet(value, key, child); }\n"
        "export func asObjectValue(value: any) -> object { return _json_as_object(value); }\n"
        "export func hasObjectKey(value: any, key: string) -> bool { return _json_object_has_value(value, key); }\n"
        "export func removeObjectKey(value: any, key: string) -> bool { return _json_object_remove_value(value, key); }\n"
        "export func objectKeys(value: any) -> [string] { return _json_object_keys_value(value); }\n"
        "export func objectGetIntPairDefault(value: any, first: string, second: string, fallback: int) -> int { return _json_object_get_int_pair_default(value, first, second, fallback); }\n"
        "export func objectKeyCount(value: any) -> int { return _json_object_key_count(value); }\n"
        "export func arrayGetJsonText(value: string, index: int) -> string { return _json_array_get(value, index); }\n"
        "export func hasJsonPath(value: string, path: string) -> bool { return _json_has(value, path); }\n"
        "export func arraySetJsonText(value: string, index: int, child: string) -> string { return _json_array_set(value, index, child); }\n"
        "export func dynamicLength(value: any) -> int { return _vjJsonDynamicLength(value); }\n"
        "export func cloneValue(value: any) -> any { return _vjJsonCloneValue(value); }\n";
    static constexpr char clock_source[] =
        "export func unixSeconds() -> int { return _vjClockUnixSeconds(); }\n"
        "export func unixMilliseconds() -> int { return _vjClockUnixMilliseconds(); }\n"
        "export func monotonicMilliseconds() -> int { return _vjClockMonotonicMilliseconds(); }\n"
        "export func sleep(milliseconds: int) -> Task<void> { return _vjClockSleep(milliseconds); }\n";
    static constexpr char gc_source[] =
        "export func metric(id: int) -> int { return _gc_metric(id); }\n"
        "export func heapBytes() -> int { return _gc_metric(1); }\n"
        "export func peakHeapBytes() -> int { return _gc_metric(2); }\n"
        "export func liveObjects() -> int { return _gc_metric(3); }\n"
        "export func totalAllocatedBytes() -> int { return _gc_metric(4); }\n"
        "export func totalFreedBytes() -> int { return _gc_metric(5); }\n"
        "export func objectsAllocated() -> int { return _gc_metric(6); }\n"
        "export func objectsFreed() -> int { return _gc_metric(7); }\n"
        "export func gcCycles() -> int { return _gc_metric(8); }\n"
        "export func totalGcTimeUs() -> int { return _gc_metric(9); }\n"
        "export func lastGcTimeUs() -> int { return _gc_metric(10); }\n"
        "export func incrementalSteps() -> int { return _gc_metric(11); }\n"
        "export func incrementalCycles() -> int { return _gc_metric(12); }\n"
        "export func totalIncrementalTimeUs() -> int { return _gc_metric(13); }\n"
        "export func isCollecting() -> bool { return _gc_metric(14) != 0; }\n"
        "export func allocationRateBytesPerSec() -> int { return _gc_metric(15); }\n"
        "export func rootCount() -> int { return _gc_metric(16); }\n"
        "export func rootStackCount() -> int { return _gc_metric(17); }\n"
        "export func rootGlobalCount() -> int { return _gc_metric(18); }\n"
        "export func rootTempCount() -> int { return _gc_metric(19); }\n"
        "export func rootReturnedCount() -> int { return _gc_metric(20); }\n"
        "export func finalizersInvoked() -> int { return _gc_metric(21); }\n"
        "export func exportReport() -> string { return _gc_export_report(); }\n";
    static constexpr char compression_source[] =
        "import { Inflation } from \"std.compressionTypes\";\n"
        "export func inflate(bytes: Bytes, encoding: string, limitBytes: int) -> Inflation { return _vjCompressionInflate(bytes, encoding, limitBytes); }\n";
    static constexpr char encoding_source[] =
        "export func decode(bytes: Bytes, charset: string) -> string? { return _vjEncodingDecode(bytes, charset); }\n";
    static constexpr char crypto_source[] =
        "import { SigningKey, VerificationKey } from \"std.cryptoTypes\";\n"
        "export func loadSigningKey(seedHex: string, publicKeyHex: string) -> SigningKey { return _vjCryptoLoadSigningKey(seedHex, publicKeyHex); }\n"
        "export func loadVerificationKey(publicKeyHex: string) -> VerificationKey { return _vjCryptoLoadVerificationKey(publicKeyHex); }\n"
        "export func signEd25519(key: SigningKey, message: string) -> string { return _vjCryptoSignEd25519(key, message); }\n"
        "export func verifyEd25519(key: VerificationKey, message: string, signature: string) -> bool { return _vjCryptoVerifyEd25519(key, message, signature); }\n"
        "export func hmacSha256(key: Bytes, message: Bytes) -> Bytes { return _vjCryptoHmacSha256(key, message); }\n"
        "export func sha1Base64(message: string) -> string { return _vjCryptoSha1Base64(message); }\n"
        "export func sha1Base64Bytes(message: Bytes) -> string { return _vjCryptoSha1Base64Bytes(message); }\n"
        "export func sha256Hex(message: string) -> string { return _vjCryptoSha256Hex(message); }\n"
        "export func randomToken(byteCount: int) -> string { return _vjCryptoRandomToken(byteCount); }\n"
        "export func uuid() -> string { return _vjCryptoUuid(); }\n"
        "export func base64UrlEncode(value: string) -> string { return _vjCryptoBase64UrlEncode(value); }\n"
        "export func base64UrlDecode(value: string) -> string? { return _vjCryptoBase64UrlDecode(value); }\n"
        "export func bcryptVerify(password: string, hash: string) -> Task<bool> { return _vjCryptoBcryptVerify(password, hash); }\n"
        "export func ed25519KeypairHex() -> string { return _vjCryptoEd25519KeypairHex(); }\n";
    static constexpr char db_source[] =
        "import { Database, Transaction, SqlValue } from \"std.dbTypes\";\n"
        "export func openDatabase(url: string) -> Task<Database> { return _vjDbOpen(url); }\n"
        "export func queryDatabase(database: Database, sql: string, parameters: [SqlValue]) -> Task<[[SqlValue]]> { return _vjDbQuery(database, sql, parameters); }\n"
        "export func observeDatabaseRevision(database: Database) -> int? { return _vjDbObserveRevision(database); }\n"
        "export func queryDatabaseSync(database: Database, sql: string, parameters: [SqlValue]) -> [[SqlValue]] { return _vjDbQuerySync(database, sql, parameters); }\n"
        "export func queryDatabaseOrNull(database: Database, sql: string, parameters: [SqlValue]) -> Task<[[SqlValue]]?> { return _vjDbQueryOrNull(database, sql, parameters); }\n"
        "export func executeDatabaseBatchOrNull(database: Database, statements: [string], parameters: [[SqlValue]]) -> Task<int?> { return _vjDbExecuteBatchOrNull(database, statements, parameters); }\n"
        "export func executeDatabaseOrNull(database: Database, sql: string, parameters: [SqlValue]) -> Task<int?> { return _vjDbExecuteOrNull(database, sql, parameters); }\n"
        "export func executeDatabaseTransactionOrNull(transaction: Transaction, sql: string, parameters: [SqlValue]) -> Task<int?> { return _vjDbExecuteTransactionOrNull(transaction, sql, parameters); }\n"
        "export func executeDatabase(database: Database, sql: string, parameters: [SqlValue]) -> Task<int> { return _vjDbExecute(database, sql, parameters); }\n"
        "export func closeDatabase(database: Database) -> Task<void> { return _vjDbClose(database); }\n"
        "export func beginDatabaseTransaction(database: Database) -> Task<Transaction> { return _vjDbBegin(database); }\n"
        "export func queryDatabaseTransactionOrNull(transaction: Transaction, sql: string, parameters: [SqlValue]) -> Task<[[SqlValue]]?> { return _vjDbQueryTransactionOrNull(transaction, sql, parameters); }\n"
        "export func queryDatabaseTransaction(transaction: Transaction, sql: string, parameters: [SqlValue]) -> Task<[[SqlValue]]> { return _vjDbQueryTransaction(transaction, sql, parameters); }\n"
        "export func executeDatabaseTransaction(transaction: Transaction, sql: string, parameters: [SqlValue]) -> Task<int> { return _vjDbExecuteTransaction(transaction, sql, parameters); }\n"
        "export func commitDatabaseTransaction(transaction: Transaction) -> Task<void> { return _vjDbCommit(transaction); }\n"
        "export func rollbackDatabaseTransaction(transaction: Transaction) -> Task<void> { return _vjDbRollback(transaction); }\n";
    static constexpr char https_source[] =
        "export func transfer(metadata: string, options: Bytes) -> Task<bool> { return _vjHttpsTransfer(metadata, options); }\n";
    static constexpr char fs_async_source[] =
        "export func existsAsync(path: string) -> Task<bool> { return _vjFsExistsAsync(path); }\n"
        "export func isFileAsync(path: string) -> Task<bool> { return _vjFsIsFileAsync(path); }\n"
        "export func isDirectoryAsync(path: string) -> Task<bool> { return _vjFsIsDirectoryAsync(path); }\n"
        "export func createDirectoryAsync(path: string) -> Task<bool> { return _vjFsCreateDirectoryAsync(path); }\n"
        "export func writeBytesAsync(path: string, contents: Bytes) -> Task<bool> { return _vjFsWriteBytesAsync(path, contents); }\n"
        "export func writePrivateBytesAsync(path: string, contents: Bytes) -> Task<bool> { return _vjFsWritePrivateBytesAsync(path, contents); }\n"
        "export func writeBytesNewAsync(path: string, contents: Bytes) -> Task<bool> { return _vjFsWriteBytesNewAsync(path, contents); }\n"
        "export func removeFileAsync(path: string) -> Task<bool> { return _vjFsRemoveFileAsync(path); }\n"
        "export func tryLockAsync(path: string) -> Task<bool> { return _vjFsTryLockAsync(path); }\n"
        "export func unlockAsync(path: string) -> Task<bool> { return _vjFsUnlockAsync(path); }\n"
        "export func commitFileAsync(path: string) -> Task<bool> { return _vjFsCommitFileAsync(path); }\n";
    static constexpr char fs_source[] =
        "import { FileMetadata } from \"std.fsTypes\";\n"
        "export func entryDirectory() -> string { return _vjFsEntryDirectory(); }\n"
        "export func currentDirectory() -> string { return _vjFsCurrentDirectory(); }\n"
        "export func absolutePath(path: string) -> string { return _vjFsAbsolutePath(path); }\n"
        "export func canonicalize(path: string) -> string { return _vjFsCanonicalize(path); }\n"
        "export func exists(path: string) -> bool { return _vjFsExists(path); }\n"
        "export func metadata(path: string) -> FileMetadata { return _vjFsMetadata(path); }\n"
        "export func isFile(path: string) -> bool { return _vjFsIsFile(path); }\n"
        "export func isDirectory(path: string) -> bool { return _vjFsIsDirectory(path); }\n"
        "export func createDirectory(path: string) -> bool { return _vjFsCreateDirectory(path); }\n"
        "export func writeBytes(path: string, contents: Bytes) -> bool { return _vjFsWriteBytes(path, contents); }\n"
        "export func writeBytesNew(path: string, contents: Bytes) -> bool { return _vjFsWriteBytesNew(path, contents); }\n"
        "export func removeFile(path: string) -> bool { return _vjFsRemoveFile(path); }\n"
        "export func readText(path: string) -> string { return _vjFsReadText(path); }\n"
        "export func readBytes(path: string, maxBytes: int) -> Bytes { return _vjFsReadBytes(path, maxBytes); }\n";
    static constexpr char bytes_source[] =
        "export func fromString(value: string) -> Bytes { return _vjBytesFromString(value); }\n"
        "export func length(value: Bytes) -> int { return _vjBytesLength(value); }\n"
        "export func byteAt(value: Bytes, index: int) -> int? { return _vjBytesByteAt(value, index); }\n"
        "export func slice(value: Bytes, start: int, end: int) -> Bytes { return _vjBytesSlice(value, start, end); }\n"
        "export func startsWith(value: Bytes, prefix: Bytes) -> bool { return _vjBytesStartsWith(value, prefix); }\n"
        "export func contains(value: Bytes, needle: Bytes) -> bool { return _vjBytesContains(value, needle); }\n"
        "export func containsAsciiIgnoreCase(value: Bytes, needle: string) -> bool { return _vjBytesContainsAsciiIgnoreCase(value, needle); }\n"
        "export func concat(left: Bytes, right: Bytes) -> Bytes { return _vjBytesConcat(left, right); }\n";
    static constexpr char string_source[] =
        "export func byteLength(arg0: string) -> int { return _vjStringByteLength(arg0); }\n"
        "export func scalarLength(arg0: string) -> int { return _vjStringScalarLength(arg0); }\n"
        "export func sliceScalars(arg0: string, arg1: int, arg2: int) -> string { return _vjStringSliceScalars(arg0, arg1, arg2); }\n"
        "export func concat(arg0: string, arg1: string) -> string { return _vjStringConcat(arg0, arg1); }\n"
        "export func concatParts(arg0: [string]) -> string { return _vjStringConcatParts(arg0); }\n"
        "export func trim(arg0: string) -> string { return _vjStringTrim(arg0); }\n"
        "export func toLower(arg0: string) -> string { return _vjStringToLower(arg0); }\n"
        "export func toUpper(arg0: string) -> string { return _vjStringToUpper(arg0); }\n"
        "export func contains(arg0: string, arg1: string) -> bool { return _vjStringContains(arg0, arg1); }\n"
        "export func startsWith(arg0: string, arg1: string) -> bool { return _vjStringStartsWith(arg0, arg1); }\n"
        "export func endsWith(arg0: string, arg1: string) -> bool { return _vjStringEndsWith(arg0, arg1); }\n"
        "export func indexOf(arg0: string, arg1: string) -> int { return _vjStringIndexOf(arg0, arg1); }\n"
        "export func indexOfFrom(arg0: string, arg1: string, arg2: int) -> int { return _vjStringIndexOfFrom(arg0, arg1, arg2); }\n"
        "export func allAsciiIn(arg0: string, arg1: string) -> bool { return _vjStringAllAsciiIn(arg0, arg1); }\n"
        "export func callableName(arg0: any) -> string { return _vjStringCallableName(arg0); }\n"
        "export func replace(arg0: string, arg1: string, arg2: string) -> string { return _vjStringReplace(arg0, arg1, arg2); }\n"
        "export func split(arg0: string, arg1: string) -> [string] { return _vjStringSplit(arg0, arg1); }\n"
        "export func integerToString(arg0: int) -> string { return _vjStringIntegerToString(arg0); }\n";

    static constexpr VJIntrinsicFunction io_functions[] = {
        {"writeStdout", VJCompilerHostIdentity::WriteStdout},
        {"writeStderr", VJCompilerHostIdentity::WriteStderr},
    };
    static constexpr VJIntrinsicFunction env_functions[] = {
        {"getEnvironmentVariable", VJCompilerHostIdentity::EnvironmentGet},
        {"lookupEnvironmentVariable", VJCompilerHostIdentity::EnvironmentLookup},
        {"setEnvironmentVariable", VJCompilerHostIdentity::EnvironmentSet},
        {"removeEnvironmentVariable", VJCompilerHostIdentity::EnvironmentRemove},
        {"environmentGeneration", VJCompilerHostIdentity::EnvironmentGeneration},
    };
    static constexpr VJIntrinsicFunction process_functions[] = {
        {"registerUncaughtException", VJCompilerHostIdentity::ProcessOnUncaughtException},
        {"spawn", VJCompilerHostIdentity::ProcessSpawn},
        {"readStdout", VJCompilerHostIdentity::ProcessReadStdout},
        {"readStderr", VJCompilerHostIdentity::ProcessReadStderr},
        {"writeStdin", VJCompilerHostIdentity::ProcessWriteStdin},
        {"closeStdin", VJCompilerHostIdentity::ProcessCloseStdin},
        {"wait", VJCompilerHostIdentity::ProcessWait},
        {"close", VJCompilerHostIdentity::ProcessClose},
    };
    static constexpr VJIntrinsicFunction node_types_functions[] = {
        {"getProperty", VJCompilerHostIdentity::NodeValueGetProperty},
        {"callMethod", VJCompilerHostIdentity::NodeValueCallMethod},
        {"callFunction", VJCompilerHostIdentity::NodeValueCallFunction},
        {"toString", VJCompilerHostIdentity::NodeValueToString},
        {"fromJson", VJCompilerHostIdentity::NodeValueFromJson},
        {"setProperty", VJCompilerHostIdentity::NodeValueSetProperty},
        {"createDictionary", VJCompilerHostIdentity::NodeValueCreateDictionary},
        {"isObject", VJCompilerHostIdentity::NodeValueIsObject},
        {"copyProperties", VJCompilerHostIdentity::NodeValueCopyProperties},
        {"loadViewEngine", VJCompilerHostIdentity::NodeValueLoadViewEngine},
        {"callFunctionWithCallback", VJCompilerHostIdentity::NodeValueCallFunctionWithCallback},
        {"stringify", VJCompilerHostIdentity::NodeValueJSONStringify},
        {"typeOf", VJCompilerHostIdentity::NodeValueTypeOf},
        {"logError", VJCompilerHostIdentity::NodeValueLogError},
        {"truncateNumber", VJCompilerHostIdentity::NodeValueTruncateNumber},
    };
    static constexpr VJIntrinsicFunction url_functions[] = {
        {"parseQueryPairs", VJCompilerHostIdentity::UrlParseQueryPairs},
        {"decodePathSegment", VJCompilerHostIdentity::UrlDecodePathSegment},
    };
    static constexpr VJIntrinsicFunction http_functions[] = {
        {"serveHttp", VJCompilerHostIdentity::HttpServe},
        {"listenHttp", VJCompilerHostIdentity::HttpListen},
        {"listenHttpNodeTargets", VJCompilerHostIdentity::HttpListenNodeTargets},
        {"listenHttpLiveNodeTargets", VJCompilerHostIdentity::HttpListenLiveNodeTargets},
        {"liveWriteHead", VJCompilerHostIdentity::HttpLiveWriteHead},
        {"liveWrite", VJCompilerHostIdentity::HttpLiveWrite},
        {"liveEnd", VJCompilerHostIdentity::HttpLiveEnd},
        {"liveEndWithCallback", VJCompilerHostIdentity::HttpLiveEndWithCallback},
        {"liveEndWithHeadAndCallback", VJCompilerHostIdentity::HttpLiveEndWithHeadAndCallback},
        {"liveHeadersSent", VJCompilerHostIdentity::HttpLiveHeadersSent},
        {"liveDestroy", VJCompilerHostIdentity::HttpLiveDestroy},
        {"liveSendFile", VJCompilerHostIdentity::HttpLiveSendFile},
        {"liveSend", VJCompilerHostIdentity::HttpLiveSend},
        {"liveWriteInformation", VJCompilerHostIdentity::HttpLiveWriteInformation},
        {"liveAddTrailers", VJCompilerHostIdentity::HttpLiveAddTrailers},
        {"liveNext", VJCompilerHostIdentity::HttpLiveNext},
        {"liveNextWithHeaders", VJCompilerHostIdentity::HttpLiveNextWithHeaders},
        {"liveNextWithError", VJCompilerHostIdentity::HttpLiveNextWithError},
        {"liveWaitDrain", VJCompilerHostIdentity::HttpLiveWaitDrain},
        {"requestBodyChunk", VJCompilerHostIdentity::HttpRequestBodyRead},
        {"requestBody", VJCompilerHostIdentity::HttpRequestBodyCollect},
        {"requestBodyTrailers", VJCompilerHostIdentity::HttpRequestBodyTrailers},
        {"serverAddress", VJCompilerHostIdentity::HttpServerAddress},
        {"closeServer", VJCompilerHostIdentity::HttpServerClose},
        {"serverTimeout", VJCompilerHostIdentity::HttpServerTimeout},
        {"socketRead", VJCompilerHostIdentity::HttpSocketRead},
        {"socketWrite", VJCompilerHostIdentity::HttpSocketWrite},
        {"socketControl", VJCompilerHostIdentity::HttpSocketControl},
        {"serverDisconnect", VJCompilerHostIdentity::HttpServerDisconnect},
        {"serverEvent", VJCompilerHostIdentity::HttpServerEvent},
        {"serverClosed", VJCompilerHostIdentity::HttpServerClosed},
        {"rateLimitConsume", VJCompilerHostIdentity::HttpRateLimitConsume},
    };
    static constexpr VJIntrinsicFunction task_functions[] = {
        {"closeTask", VJCompilerHostIdentity::TaskClose},
    };
    static constexpr VJIntrinsicFunction http_router_functions[] = {
        {"compileRoutes", VJCompilerHostIdentity::HttpRouteCompile},
        {"matchRoute", VJCompilerHostIdentity::HttpRouteMatch},
        {"resolveRoute", VJCompilerHostIdentity::HttpRouteResolve},
    };
    static constexpr VJIntrinsicFunction regexp_functions[] = {
        {"compile", VJCompilerHostIdentity::RegExpCompile},
        {"exec", VJCompilerHostIdentity::RegExpExec},
        {"lastIndex", VJCompilerHostIdentity::RegExpLastIndex},
        {"setLastIndex", VJCompilerHostIdentity::RegExpSetLastIndex},
        {"source", VJCompilerHostIdentity::RegExpSource},
        {"flags", VJCompilerHostIdentity::RegExpFlags},
    };
    static constexpr VJIntrinsicFunction markdown_functions[] = {
        {"renderHtml", VJCompilerHostIdentity::MarkdownRenderHtml},
    };
    static constexpr VJIntrinsicFunction datetime_functions[] = {
        {"formatUtc", VJCompilerHostIdentity::DatetimeFormatUtc},
        {"parseUtc", VJCompilerHostIdentity::DatetimeParseUtc},
    };
    static constexpr VJIntrinsicFunction json_functions[] = {
        {"isValidJson", VJCompilerHostIdentity::JsonIsValid},
        {"parseJson", VJCompilerHostIdentity::JsonParse},
        {"stringifyJson", VJCompilerHostIdentity::JsonStringify},
        {"valueType", VJCompilerHostIdentity::JsonValueType},
        {"parseJsonValue", VJCompilerHostIdentity::JsonParseValue},
        {"stringifyJsonValue", VJCompilerHostIdentity::JsonStringifyValue},
        {"createJsonObject", VJCompilerHostIdentity::JsonObjectCreate},
        {"setJsonObject", VJCompilerHostIdentity::JsonObjectSet},
        {"asObjectValue", VJCompilerHostIdentity::JsonAsObject},
        {"hasObjectKey", VJCompilerHostIdentity::JsonObjectHas},
        {"removeObjectKey", VJCompilerHostIdentity::JsonObjectRemove},
        {"objectKeys", VJCompilerHostIdentity::JsonObjectKeys},
        {"objectGetIntPairDefault", VJCompilerHostIdentity::JsonObjectGetIntPairDefault},
        {"objectKeyCount", VJCompilerHostIdentity::JsonObjectKeyCount},
        {"arrayGetJsonText", VJCompilerHostIdentity::JsonLegacyArrayGet},
        {"hasJsonPath", VJCompilerHostIdentity::JsonLegacyHas},
        {"arraySetJsonText", VJCompilerHostIdentity::JsonLegacyArraySet},
        {"dynamicLength", VJCompilerHostIdentity::JsonDynamicLength},
        {"cloneValue", VJCompilerHostIdentity::JsonCloneValue},
    };
    static constexpr VJIntrinsicFunction clock_functions[] = {
        {"unixSeconds", VJCompilerHostIdentity::ClockUnixSeconds},
        {"unixMilliseconds", VJCompilerHostIdentity::ClockUnixMilliseconds},
        {"monotonicMilliseconds", VJCompilerHostIdentity::ClockMonotonicMilliseconds},
        {"sleep", VJCompilerHostIdentity::ClockSleep},
    };
    static constexpr VJIntrinsicFunction compression_functions[] = {
        {"inflate", VJCompilerHostIdentity::CompressionInflate},
    };
    static constexpr VJIntrinsicFunction encoding_functions[] = {
        {"decode", VJCompilerHostIdentity::EncodingDecode},
    };
    static constexpr VJIntrinsicFunction crypto_functions[] = {
        {"sha1Base64", VJCompilerHostIdentity::CryptoSha1Base64},
        {"sha1Base64Bytes", VJCompilerHostIdentity::CryptoSha1Base64Bytes},
        {"loadSigningKey", VJCompilerHostIdentity::CryptoLoadSigningKey},
        {"loadVerificationKey", VJCompilerHostIdentity::CryptoLoadVerificationKey},
        {"signEd25519", VJCompilerHostIdentity::CryptoSignEd25519},
        {"verifyEd25519", VJCompilerHostIdentity::CryptoVerifyEd25519},
        {"hmacSha256", VJCompilerHostIdentity::CryptoHmacSha256},
        {"sha256Hex", VJCompilerHostIdentity::CryptoSha256Hex},
        {"randomToken", VJCompilerHostIdentity::CryptoRandomToken},
        {"uuid", VJCompilerHostIdentity::CryptoUuid},
        {"base64UrlEncode", VJCompilerHostIdentity::CryptoBase64UrlEncode},
        {"base64UrlDecode", VJCompilerHostIdentity::CryptoBase64UrlDecode},
        {"bcryptVerify", VJCompilerHostIdentity::CryptoBcryptVerify},
        {"ed25519KeypairHex", VJCompilerHostIdentity::CryptoEd25519KeypairHex},
    };
    static constexpr VJIntrinsicFunction db_functions[] = {
        {"openDatabase", VJCompilerHostIdentity::DbOpen},
        {"queryDatabase", VJCompilerHostIdentity::DbQuery},
        {"queryDatabaseSync", VJCompilerHostIdentity::DbQuerySync},
        {"observeDatabaseRevision", VJCompilerHostIdentity::DbObserveRevision},
        {"queryDatabaseOrNull", VJCompilerHostIdentity::DbQueryOrNull},
        {"executeDatabaseBatchOrNull", VJCompilerHostIdentity::DbExecuteBatchOrNull},
        {"executeDatabaseOrNull", VJCompilerHostIdentity::DbExecuteOrNull},
        {"executeDatabaseTransactionOrNull", VJCompilerHostIdentity::DbExecuteTransactionOrNull},
        {"executeDatabase", VJCompilerHostIdentity::DbExecute},
        {"closeDatabase", VJCompilerHostIdentity::DbClose},
        {"beginDatabaseTransaction", VJCompilerHostIdentity::DbBegin},
        {"queryDatabaseTransactionOrNull", VJCompilerHostIdentity::DbQueryTransactionOrNull},
        {"queryDatabaseTransaction", VJCompilerHostIdentity::DbQueryTransaction},
        {"executeDatabaseTransaction", VJCompilerHostIdentity::DbExecuteTransaction},
        {"commitDatabaseTransaction", VJCompilerHostIdentity::DbCommit},
        {"rollbackDatabaseTransaction", VJCompilerHostIdentity::DbRollback},
    };
    static constexpr VJIntrinsicFunction https_functions[] = {
        {"transfer", VJCompilerHostIdentity::HttpsTransfer},
    };
    static constexpr VJIntrinsicFunction fs_async_functions[] = {
        {"existsAsync", VJCompilerHostIdentity::FsExistsAsync},
        {"isFileAsync", VJCompilerHostIdentity::FsIsFileAsync},
        {"isDirectoryAsync", VJCompilerHostIdentity::FsIsDirectoryAsync},
        {"createDirectoryAsync", VJCompilerHostIdentity::FsCreateDirectoryAsync},
        {"writeBytesAsync", VJCompilerHostIdentity::FsWriteBytesAsync},
        {"writePrivateBytesAsync", VJCompilerHostIdentity::FsWritePrivateBytesAsync},
        {"writeBytesNewAsync", VJCompilerHostIdentity::FsWriteBytesNewAsync},
        {"removeFileAsync", VJCompilerHostIdentity::FsRemoveFileAsync},
        {"tryLockAsync", VJCompilerHostIdentity::FsTryLockAsync},
        {"unlockAsync", VJCompilerHostIdentity::FsUnlockAsync},
        {"commitFileAsync", VJCompilerHostIdentity::FsCommitFileAsync},
    };
    static constexpr VJIntrinsicFunction fs_functions[] = {
        {"entryDirectory", VJCompilerHostIdentity::FsEntryDirectory},
        {"currentDirectory", VJCompilerHostIdentity::FsCurrentDirectory},
        {"absolutePath", VJCompilerHostIdentity::FsAbsolutePath},
        {"canonicalize", VJCompilerHostIdentity::FsCanonicalize},
        {"exists", VJCompilerHostIdentity::FsExists},
        {"metadata", VJCompilerHostIdentity::FsMetadata},
        {"isFile", VJCompilerHostIdentity::FsIsFile},
        {"isDirectory", VJCompilerHostIdentity::FsIsDirectory},
        {"createDirectory", VJCompilerHostIdentity::FsCreateDirectory},
        {"writeBytes", VJCompilerHostIdentity::FsWriteBytes},
        {"writeBytesNew", VJCompilerHostIdentity::FsWriteBytesNew},
        {"removeFile", VJCompilerHostIdentity::FsRemoveFile},
        {"readText", VJCompilerHostIdentity::FsReadText},
        {"readBytes", VJCompilerHostIdentity::FsReadBytes},
    };
    static constexpr VJIntrinsicFunction bytes_functions[] = {
        {"fromString", VJCompilerHostIdentity::BytesFromString},
        {"length", VJCompilerHostIdentity::BytesLength},
        {"byteAt", VJCompilerHostIdentity::BytesByteAt},
        {"slice", VJCompilerHostIdentity::BytesSlice},
        {"startsWith", VJCompilerHostIdentity::BytesStartsWith},
        {"contains", VJCompilerHostIdentity::BytesContains},
        {"containsAsciiIgnoreCase", VJCompilerHostIdentity::BytesContainsAsciiIgnoreCase},
        {"concat", VJCompilerHostIdentity::BytesConcat},
    };
    static constexpr VJIntrinsicFunction string_functions[] = {
        {"byteLength", VJCompilerHostIdentity::StringHostByteLength},
        {"scalarLength", VJCompilerHostIdentity::StringHostScalarLength},
        {"sliceScalars", VJCompilerHostIdentity::StringHostSliceScalars},
        {"concat", VJCompilerHostIdentity::StringHostConcat},
        {"concatParts", VJCompilerHostIdentity::StringHostConcatParts},
        {"trim", VJCompilerHostIdentity::StringHostTrim},
        {"toLower", VJCompilerHostIdentity::StringHostToLower},
        {"toUpper", VJCompilerHostIdentity::StringHostToUpper},
        {"contains", VJCompilerHostIdentity::StringHostContains},
        {"startsWith", VJCompilerHostIdentity::StringHostStartsWith},
        {"endsWith", VJCompilerHostIdentity::StringHostEndsWith},
        {"indexOf", VJCompilerHostIdentity::StringHostIndexOf},
        {"indexOfFrom", VJCompilerHostIdentity::StringHostIndexOfFrom},
        {"allAsciiIn", VJCompilerHostIdentity::StringHostAllAsciiIn},
        {"callableName", VJCompilerHostIdentity::StringCallableName},
        {"replace", VJCompilerHostIdentity::StringHostReplace},
        {"split", VJCompilerHostIdentity::StringHostSplit},
        {"integerToString", VJCompilerHostIdentity::StringHostIntegerToString},
    };
#endif
    static constexpr VJIntrinsicModuleSource modules[] = {
        {"intrinsic.io", "/__vj_intrinsic__/io.vj", "std.io", io_source,
         sizeof(io_source) - 1, io_functions, std::size(io_functions)},
        {"intrinsic.task", "/__vj_intrinsic__/task.vj", "std.task", task_source,
         sizeof(task_source) - 1, task_functions, std::size(task_functions)},
#ifdef VJ_CPP_PRODUCT_EXECUTION
        {"intrinsic.process", "/__vj_intrinsic__/process.vj", "std.process", process_source,
         sizeof(process_source) - 1, process_functions, std::size(process_functions)},
        {"intrinsic.nodeTypes", "/__vj_intrinsic__/nodeTypes.vj", "std.nodeTypes", node_types_source,
         sizeof(node_types_source) - 1, node_types_functions, std::size(node_types_functions)},
        {"intrinsic.url", "/__vj_intrinsic__/url.vj", "std.url", url_source, sizeof(url_source) - 1, url_functions, std::size(url_functions)},
        {"intrinsic.http", "/__vj_intrinsic__/http.vj", "std.http", http_source, sizeof(http_source) - 1, http_functions, std::size(http_functions)},
        {"intrinsic.httpRouter", "/__vj_intrinsic__/httpRouter.vj", "std.httpRouter", http_router_source, sizeof(http_router_source) - 1, http_router_functions, std::size(http_router_functions)},
        {"intrinsic.regexp", "/__vj_intrinsic__/regexp.vj", "std.regexp", regexp_source, sizeof(regexp_source) - 1, regexp_functions, std::size(regexp_functions)},
        {"intrinsic.markdown", "/__vj_intrinsic__/markdown.vj", "std.markdown", markdown_source, sizeof(markdown_source) - 1, markdown_functions, std::size(markdown_functions)},
        {"intrinsic.datetime", "/__vj_intrinsic__/datetime.vj", "std.datetime", datetime_source, sizeof(datetime_source) - 1, datetime_functions, std::size(datetime_functions)},
        {"intrinsic.json", "/__vj_intrinsic__/json.vj", "std.json", json_source, sizeof(json_source) - 1, json_functions, std::size(json_functions)},
        {"intrinsic.clock", "/__vj_intrinsic__/clock.vj", "std.clock", clock_source, sizeof(clock_source) - 1, clock_functions, std::size(clock_functions)},
        {"intrinsic.gc", "/__vj_intrinsic__/gc.vj", "std.gc", gc_source, sizeof(gc_source) - 1},
        {"intrinsic.compression", "/__vj_intrinsic__/compression.vj", "std.compression", compression_source, sizeof(compression_source) - 1, compression_functions, std::size(compression_functions)},
        {"intrinsic.encoding", "/__vj_intrinsic__/encoding.vj", "std.encoding", encoding_source, sizeof(encoding_source) - 1, encoding_functions, std::size(encoding_functions)},
        {"intrinsic.crypto", "/__vj_intrinsic__/crypto.vj", "std.crypto", crypto_source, sizeof(crypto_source) - 1, crypto_functions, std::size(crypto_functions)},
        {"intrinsic.db", "/__vj_intrinsic__/db.vj", "std.db", db_source, sizeof(db_source) - 1, db_functions, std::size(db_functions)},
        {"intrinsic.fsAsync", "/__vj_intrinsic__/fsAsync.vj", "std.fs", fs_async_source, sizeof(fs_async_source) - 1, fs_async_functions, std::size(fs_async_functions)},
        {"intrinsic.https", "/__vj_intrinsic__/https.vj", "std.https", https_source, sizeof(https_source) - 1, https_functions, std::size(https_functions)},
        {"intrinsic.fs", "/__vj_intrinsic__/fs.vj", "std.fs", fs_source, sizeof(fs_source) - 1, fs_functions, std::size(fs_functions)},
        {"intrinsic.bytes", "/__vj_intrinsic__/bytes.vj", "std.bytes", bytes_source, sizeof(bytes_source) - 1, bytes_functions, std::size(bytes_functions)},
        {"intrinsic.string", "/__vj_intrinsic__/string.vj", "std.string", string_source, sizeof(string_source) - 1, string_functions, std::size(string_functions)},
        {"intrinsic.env", "/__vj_intrinsic__/env.vj", "std.env", env_source,
         sizeof(env_source) - 1, env_functions, std::size(env_functions)},
#endif
    };
    if (count) *count = sizeof(modules) / sizeof(modules[0]);
    return modules;
}

inline const VJIntrinsicModuleSource* vj_intrinsic_module_by_import_path(
    const char* import_path) {
    if (!import_path) return nullptr;
    size_t count = 0;
    const VJIntrinsicModuleSource* modules = vj_intrinsic_module_sources(&count);
    for (size_t i = 0; i < count; ++i) {
        const auto& module = modules[i];
        if (std::strcmp(import_path, module.import_path) == 0) return &module;
    }
    return nullptr;
}

inline const VJIntrinsicModuleSource* vj_intrinsic_module_by_virtual_path(
    const char* virtual_path) {
    if (!virtual_path) return nullptr;
    // The provider table is deliberately the single identity/source registry.
    // Additions here automatically share the ordinary module cache lifecycle.
    size_t count = 0;
    const VJIntrinsicModuleSource* modules = vj_intrinsic_module_sources(&count);
    for (size_t i = 0; i < count; ++i) {
        const auto& module = modules[i];
        if (std::strcmp(virtual_path, module.virtual_path) == 0) return &module;
    }
    return nullptr;
}

inline bool vj_intrinsic_module_owns_builtin(const char* virtual_path,
                                             const char* owner_module) {
    const VJIntrinsicModuleSource* module =
        vj_intrinsic_module_by_virtual_path(virtual_path);
    return module && module->builtin_owner_module && owner_module &&
           std::strcmp(module->builtin_owner_module, owner_module) == 0;
}

inline const VJIntrinsicFunction* vj_intrinsic_function_by_name(
    const VJIntrinsicModuleSource* module, const char* name, size_t name_length) {
    if (!module || !name || !module->functions) return nullptr;
    for (size_t index = 0; index < module->function_count; ++index) {
        if (module->functions[index].name &&
            std::strlen(module->functions[index].name) == name_length &&
            std::memcmp(module->functions[index].name, name, name_length) == 0) {
            return &module->functions[index];
        }
    }
    return nullptr;
}

#endif
