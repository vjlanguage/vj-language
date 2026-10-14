#!/usr/bin/env python3
"""Check the B05 libuv HTTP client terminal result conversion contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/vm/net_backend_libuv_http_client.cpp"
HEADER = ROOT / "include/vj/net_backend_libuv_http_client_impl.hpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"
BUILD = ROOT / "build/tests/cpp20.zig"
INTEROP = ROOT / "src/vm/net_backend_libuv_interop.cpp"
NON_2XX_TEST = ROOT / "tests/misc/testNetHttpGetResultNon2xx.vj"
POST_NON_2XX_TEST = ROOT / "tests/misc/testNetHttpPostResultNon2xx.vj"
REQUEST_NON_2XX_TEST = ROOT / "tests/misc/testNetHttpRequestResultNon2xx.vj"
MALFORMED_TEST = ROOT / "tests/misc/testNetHttpGetResultMalformed.vj"
MALFORMED_RUNNER = ROOT / "scripts/checks/runtime/check_vj_net_http_get_result_malformed_vm_native.sh"
CANCELLATION_TEST = ROOT / "tests/misc/testNetHttpGetResultCancellation.vj"
INFLIGHT_CANCELLATION_TEST = ROOT / "tests/misc/testNetHttpGetResultInFlightCancellation.vj"
POST_INFLIGHT_CANCELLATION_TEST = ROOT / "tests/misc/testNetHttpPostResultInFlightCancellation.vj"
REQUEST_INFLIGHT_CANCELLATION_TEST = ROOT / "tests/misc/testNetHttpRequestResultInFlightCancellation.vj"
STATUS_INFLIGHT_CANCELLATION_TEST = ROOT / "tests/misc/testNetHttpStatusResultInFlightCancellation.vj"
BODY_LIMIT_TEST = ROOT / "tests/misc/testNetHttpResultBodyLimit.vj"
REDIRECT_TEST = ROOT / "tests/misc/testNetHttpGetResultRedirect.vj"
POST_REDIRECT_TEST = ROOT / "tests/misc/testNetHttpPostResultRedirect.vj"
REQUEST_REDIRECT_TEST = ROOT / "tests/misc/testNetHttpRequestResultRedirect.vj"
STATUS_REDIRECT_TEST = ROOT / "tests/misc/testNetHttpStatusResultRedirect.vj"
POST_MALFORMED_TEST = ROOT / "tests/misc/testNetHttpPostResultMalformed.vj"
POST_MALFORMED_RUNNER = ROOT / "scripts/checks/runtime/check_vj_net_http_post_result_malformed_vm_native.sh"
REQUEST_MALFORMED_TEST = ROOT / "tests/misc/testNetHttpRequestResultMalformed.vj"
REQUEST_MALFORMED_RUNNER = ROOT / "scripts/checks/runtime/check_vj_net_http_request_result_malformed_vm_native.sh"
STATUS_MALFORMED_TEST = ROOT / "tests/misc/testNetHttpStatusResultMalformed.vj"
STATUS_MALFORMED_RUNNER = ROOT / "scripts/checks/runtime/check_vj_net_http_status_result_malformed_vm_native.sh"
RESULT_RUNNERS = {
    "GET": (ROOT / "scripts/checks/runtime/check_vj_net_http_get_result_vm_native.sh",
            "testNetHttpGetResult.vj", "testNetHttpGetResultInvalid.vj"),
    "POST": (ROOT / "scripts/checks/runtime/check_vj_net_http_post_result_vm_native.sh",
             "testNetHttpPostResult.vj", "testNetHttpPostResultInvalid.vj"),
    "request": (ROOT / "scripts/checks/runtime/check_vj_net_http_request_result_vm_native.sh",
                 "testNetHttpRequestResult.vj", "testNetHttpRequestResultInvalid.vj"),
    "status": (ROOT / "scripts/checks/runtime/check_vj_net_http_status_result_vm_native.sh",
               "testNetHttpStatusResult.vj", "testNetHttpStatusResultInvalid.vj"),
}


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    header = HEADER.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")
    interop = INTEROP.read_text(encoding="utf-8")
    non_2xx_test = NON_2XX_TEST.read_text(encoding="utf-8")
    post_non_2xx_test = POST_NON_2XX_TEST.read_text(encoding="utf-8")
    request_non_2xx_test = REQUEST_NON_2XX_TEST.read_text(encoding="utf-8")
    malformed_test = MALFORMED_TEST.read_text(encoding="utf-8")
    malformed_runner = MALFORMED_RUNNER.read_text(encoding="utf-8")
    cancellation_test = CANCELLATION_TEST.read_text(encoding="utf-8")
    inflight_cancellation_test = INFLIGHT_CANCELLATION_TEST.read_text(encoding="utf-8")
    post_inflight_cancellation_test = POST_INFLIGHT_CANCELLATION_TEST.read_text(encoding="utf-8")
    request_inflight_cancellation_test = REQUEST_INFLIGHT_CANCELLATION_TEST.read_text(encoding="utf-8")
    status_inflight_cancellation_test = STATUS_INFLIGHT_CANCELLATION_TEST.read_text(encoding="utf-8")
    body_limit_test = BODY_LIMIT_TEST.read_text(encoding="utf-8")
    redirect_test = REDIRECT_TEST.read_text(encoding="utf-8")
    post_redirect_test = POST_REDIRECT_TEST.read_text(encoding="utf-8")
    request_redirect_test = REQUEST_REDIRECT_TEST.read_text(encoding="utf-8")
    status_redirect_test = STATUS_REDIRECT_TEST.read_text(encoding="utf-8")
    post_malformed_test = POST_MALFORMED_TEST.read_text(encoding="utf-8")
    post_malformed_runner = POST_MALFORMED_RUNNER.read_text(encoding="utf-8")
    request_malformed_test = REQUEST_MALFORMED_TEST.read_text(encoding="utf-8")
    request_malformed_runner = REQUEST_MALFORMED_RUNNER.read_text(encoding="utf-8")
    status_malformed_test = STATUS_MALFORMED_TEST.read_text(encoding="utf-8")
    status_malformed_runner = STATUS_MALFORMED_RUNNER.read_text(encoding="utf-8")
    runners = {name: (path.read_text(encoding="utf-8"), positive, negative)
               for name, (path, positive, negative) in RESULT_RUNNERS.items()}

    for forbidden, label in (
        ("requests::", "vendor request path"),
        ("curl", "external process fallback"),
        ("uv_run(", "nested event loop"),
    ):
        if forbidden in source:
            raise AssertionError(f"forbidden {label}: {forbidden}")
    for forbidden, label in (
        ("vj::net::libhv::vj_backend_http", "public libhv client route"),
        ("requests::", "public vendor request route"),
    ):
        if forbidden in interop:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    for snippet, label in (
        ("struct VjNetLibuvHttpClientResult", "stable result value"),
        ("bool complete = false", "terminal completion bit"),
        ("bool transport_failed = false", "transport failure classification"),
        ("net_libuv_http_client_result_impl", "single result conversion seam"),
        ("net_libuv_http_client_execute_impl", "owner-loop execute seam"),
        ("net_libuv_http_client_close_impl", "terminal close seam"),
        ("ResponseBodyComplete", "successful terminal conversion"),
        ("VjNetLibuvHttpClientConnectState::Failed", "failed terminal conversion"),
        ("VjNetLibuvHttpClientConnectState::Cancelled", "cancelled terminal conversion"),
        ("cancellation_future", "request cancellation source"),
        ("vj_future_state", "cancellation observation"),
    ):
        require(header if snippet.startswith("struct") or snippet.startswith("bool complete") or
                snippet.startswith("bool transport") else source, snippet, label)

    for snippet, label in (
        ("completed body result is available", "success value evidence"),
        ("result preserves status code", "status evidence"),
        ("result preserves response body", "body evidence"),
        ("result preserves response headers", "header evidence"),
        ("failed state converts to transport result", "failure value evidence"),
        ("owner loop reaches terminal result", "owner-loop execute evidence"),
        ("timeout converts to transport result", "timeout value evidence"),
        ("VM owner is created", "VM owner evidence"),
        ("native owner begins shutdown", "native owner evidence"),
        ("libuv HTTP client public facade", "public facade evidence"),
        ("redirect reaches final body", "public redirect evidence"),
        ("body limit fails before transport", "public body-limit evidence"),
    ):
        require(test, snippet, label)

    require(build, "test-libuv-http-client-response", "response conversion target")
    require(build, "test-libuv-http-client-tls", "TLS timeout conversion target")
    for name, (runner, positive, negative) in runners.items():
        require(runner, "--emit exe", f"{name} native build")
        require(runner, positive, f"{name} VJ fixture")
        require(runner, negative, f"{name} negative VJ fixture")
        require(runner, f"VJ net HTTP {name} Result VM-native matrix passed",
                f"{name} runner completion marker")
    get_runner = runners["GET"][0]
    post_runner = runners["POST"][0]
    require(get_runner, "testNetHttpGetResultNon2xx.vj", "GET non-2xx fixture")
    require(get_runner, "self.send_response(404)", "GET non-2xx peer status")
    require(get_runner, "testNetHttpGetResultCancellation.vj", "GET cancellation fixture")
    require(get_runner, "cancellation-native.out", "GET cancellation native build")
    require(get_runner, "testNetHttpGetResultInFlightCancellation.vj",
            "GET in-flight cancellation fixture")
    require(get_runner, "inflight-cancellation-native.out",
            "GET in-flight cancellation native build")
    require(cancellation_test, "createCancellationToken", "cancellation source creation")
    require(cancellation_test, "cancelToken(token)", "cancellation source trigger")
    require(cancellation_test, "!task.cancelToken(token)", "duplicate cancellation negative")
    require(cancellation_test, 'error.code == "cancelled"', "cancelled result mapping")
    require(cancellation_test, "closeCancellationToken(token)", "cancellation source close")
    require(inflight_cancellation_test, "createCancellationTokenAfter(25)",
            "owner-loop cancellation source")
    require(inflight_cancellation_test, "isTokenCancelled(token)",
            "owner-loop cancellation observation")
    require(inflight_cancellation_test, "!task.cancelToken(token)",
            "timer cancellation duplicate negative")
    require(inflight_cancellation_test, 'error.code == "cancelled"',
            "in-flight cancelled result mapping")
    require(post_runner, "testNetHttpPostResultInFlightCancellation.vj",
            "POST in-flight cancellation fixture")
    require(post_runner, "inflight-cancellation-native.out",
            "POST in-flight cancellation native build")
    require(post_runner, "self.path == \"/post-stall\"",
            "POST stalled peer")
    require(post_inflight_cancellation_test, "createCancellationTokenAfter(25)",
            "POST owner-loop cancellation source")
    require(post_inflight_cancellation_test, "httpPostResultWithCancellation",
            "POST cancellation facade")
    require(post_inflight_cancellation_test, 'error.operation == "httpPost"',
            "POST cancelled operation mapping")
    require(post_inflight_cancellation_test, 'error.code == "cancelled"',
            "POST in-flight cancelled result mapping")
    require(post_inflight_cancellation_test, "!task.cancelToken(token)",
            "POST timer cancellation duplicate negative")
    request_runner = runners["request"][0]
    require(request_runner, "testNetHttpRequestResultInFlightCancellation.vj",
            "request in-flight cancellation fixture")
    require(request_runner, "inflight-cancellation-native.out",
            "request in-flight cancellation native build")
    require(request_runner, "self.path == \"/request-stall\"",
            "request stalled peer")
    require(request_inflight_cancellation_test, "createCancellationTokenAfter(25)",
            "request owner-loop cancellation source")
    require(request_inflight_cancellation_test, "httpRequestResultWithCancellation",
            "request cancellation facade")
    require(request_inflight_cancellation_test, 'error.operation == "httpRequest"',
            "request cancelled operation mapping")
    require(request_inflight_cancellation_test, 'error.code == "cancelled"',
            "request in-flight cancelled result mapping")
    require(request_inflight_cancellation_test, "!task.cancelToken(token)",
            "request timer cancellation duplicate negative")
    status_runner = runners["status"][0]
    require(status_runner, "testNetHttpStatusResultInFlightCancellation.vj",
            "status in-flight cancellation fixture")
    require(status_runner, "inflight-cancellation-native.out",
            "status in-flight cancellation native build")
    require(status_runner, 'self.path == "/status-stall"',
            "status stalled peer")
    require(status_inflight_cancellation_test, "createCancellationTokenAfter(25)",
            "status owner-loop cancellation source")
    require(status_inflight_cancellation_test, "httpStatusResultWithCancellation",
            "status cancellation facade")
    require(status_inflight_cancellation_test, 'error.operation == "httpStatus"',
            "status cancelled operation mapping")
    require(status_inflight_cancellation_test, 'error.code == "cancelled"',
            "status in-flight cancelled result mapping")
    require(status_inflight_cancellation_test, "!task.cancelToken(token)",
            "status timer cancellation duplicate negative")
    get_runner = runners["GET"][0]
    require(get_runner, "testNetHttpResultBodyLimit.vj", "public body-limit fixture")
    require(get_runner, "body-too-large", "GET body-limit peer")
    require(get_runner, "post-body-too-large", "POST body-limit peer")
    require(get_runner, "request-body-too-large", "request body-limit peer")
    require(get_runner, "body-limit-native.out", "body-limit native build")
    require(body_limit_test, "httpGetResult", "GET body-limit facade")
    require(body_limit_test, "httpPostResult", "POST body-limit facade")
    require(body_limit_test, "httpRequestResult", "request body-limit facade")
    require(body_limit_test, "response body is too large", "body-limit error mapping")
    require(get_runner, "testNetHttpGetResultRedirect.vj", "public redirect fixture")
    for snippet, label in (
        ("redirect-final", "redirect success peer"),
        ("redirect-missing", "missing Location peer"),
        ("redirect-invalid", "invalid Location peer"),
        ("redirect-cross-scheme", "cross-scheme peer"),
        ("redirect-loop", "redirect limit peer"),
        ("redirect reaches final body", "redirect success assertion"),
        ("redirect Location is missing", "missing Location assertion"),
        ("redirect Location is invalid", "invalid Location assertion"),
        ("cross-scheme redirect is rejected", "cross-scheme assertion"),
        ("redirect limit exceeded", "redirect limit assertion"),
    ):
        require(redirect_test if "assertion" in label else get_runner, snippet, label)
    require(get_runner, "redirect-native.out", "redirect native build")
    require(post_runner, "testNetHttpPostResultRedirect.vj", "public POST redirect fixture")
    require(post_runner, "post-redirect-final", "POST redirect success peer")
    require(post_runner, "post-redirect-missing", "POST missing Location peer")
    require(post_runner, "post-redirect-invalid", "POST invalid Location peer")
    require(post_runner, "post-redirect-cross-scheme", "POST cross-scheme peer")
    require(post_runner, "post-redirect-loop", "POST redirect limit peer")
    require(post_runner, "redirect-native.out", "POST redirect native build")
    for snippet, label in (
        ("post-redirect-final-body", "POST redirect success assertion"),
        ("redirect Location is missing", "POST missing Location assertion"),
        ("redirect Location is invalid", "POST invalid Location assertion"),
        ("cross-scheme redirect is rejected", "POST cross-scheme assertion"),
        ("redirect limit exceeded", "POST redirect limit assertion"),
    ):
        require(post_redirect_test, snippet, label)
    request_runner = runners["request"][0]
    require(request_runner, "testNetHttpRequestResultRedirect.vj", "public request redirect fixture")
    for snippet, label in (
        ("request-redirect-final", "request redirect success peer"),
        ("request-redirect-missing", "request missing Location peer"),
        ("request-redirect-invalid", "request invalid Location peer"),
        ("request-redirect-cross-scheme", "request cross-scheme peer"),
        ("request-redirect-loop", "request redirect limit peer"),
        ("redirect-native.out", "request redirect native build"),
    ):
        require(request_runner, snippet, label)
    for snippet, label in (
        ("request-redirect-final-body", "request redirect success assertion"),
        ("redirect Location is missing", "request missing Location assertion"),
        ("redirect Location is invalid", "request invalid Location assertion"),
        ("cross-scheme redirect is rejected", "request cross-scheme assertion"),
        ("redirect limit exceeded", "request redirect limit assertion"),
    ):
        require(request_redirect_test, snippet, label)
    status_runner = runners["status"][0]
    require(status_runner, "testNetHttpStatusResultRedirect.vj", "public status redirect fixture")
    for snippet, label in (
        ("status-redirect-final", "status redirect success peer"),
        ("status-redirect-missing", "status missing Location peer"),
        ("status-redirect-invalid", "status invalid Location peer"),
        ("status-redirect-cross-scheme", "status cross-scheme peer"),
        ("status-redirect-loop", "status redirect limit peer"),
        ("redirect-native.out", "status redirect native build"),
    ):
        require(status_runner, snippet, label)
    for snippet, label in (
        ("status == 204", "status redirect success assertion"),
        ("redirect Location is missing", "status missing Location assertion"),
        ("redirect Location is invalid", "status invalid Location assertion"),
        ("cross-scheme redirect is rejected", "status cross-scheme assertion"),
        ("redirect limit exceeded", "status redirect limit assertion"),
    ):
        require(status_redirect_test, snippet, label)
    require(non_2xx_test, "Result::Ok(body)", "GET non-2xx success result")
    require(non_2xx_test, "network-non2xx-body", "GET non-2xx body result")
    require(post_runner, "testNetHttpPostResultNon2xx.vj", "POST non-2xx fixture")
    require(post_runner, "self.send_response(422)", "POST non-2xx peer status")
    require(post_non_2xx_test, "Result::Ok(body)", "POST non-2xx success result")
    require(post_non_2xx_test, "post-non2xx-body", "POST non-2xx body result")
    request_runner = runners["request"][0]
    require(request_runner, "testNetHttpRequestResultNon2xx.vj", "request non-2xx fixture")
    require(request_runner, "self.send_response(409)", "request non-2xx peer status")
    require(request_non_2xx_test, "Result::Ok(body)", "request non-2xx success result")
    require(request_non_2xx_test, "request-non2xx-body", "request non-2xx body result")
    require(malformed_runner, "testNetHttpGetResultMalformed.vj", "malformed VJ fixture")
    require(malformed_runner, "Content-Length: nope", "malformed peer response")
    require(malformed_runner, "--emit exe", "malformed native build")
    require(malformed_test, "Result::Err(error)", "malformed transport result")
    require(malformed_test, "response head is malformed", "malformed error mapping")
    require(malformed_runner, "VJ net HTTP GET malformed Result VM-native matrix passed",
            "malformed runner completion marker")
    require(post_malformed_runner, "testNetHttpPostResultMalformed.vj", "POST malformed VJ fixture")
    require(post_malformed_runner, "Content-Length: nope", "POST malformed peer response")
    require(post_malformed_runner, "--emit exe", "POST malformed native build")
    require(post_malformed_test, "Result::Err(error)", "POST malformed transport result")
    require(post_malformed_test, "response head is malformed", "POST malformed error mapping")
    require(post_malformed_runner, "VJ net HTTP POST malformed Result VM-native matrix passed",
            "POST malformed runner completion marker")
    require(request_malformed_runner, "testNetHttpRequestResultMalformed.vj", "request malformed VJ fixture")
    require(request_malformed_runner, "Content-Length: nope", "request malformed peer response")
    require(request_malformed_runner, "--emit exe", "request malformed native build")
    require(request_malformed_test, "Result::Err(error)", "request malformed transport result")
    require(request_malformed_test, "response head is malformed", "request malformed error mapping")
    require(request_malformed_runner, "VJ net HTTP request malformed Result VM-native matrix passed",
            "request malformed runner completion marker")
    require(status_malformed_runner, "testNetHttpStatusResultMalformed.vj", "status malformed VJ fixture")
    require(status_malformed_runner, "Content-Length: nope", "status malformed peer response")
    require(status_malformed_runner, "--emit exe", "status malformed native build")
    require(status_malformed_test, "Result::Err(error)", "status malformed transport result")
    require(status_malformed_test, "response head is malformed", "status malformed error mapping")
    require(status_malformed_runner, "VJ net HTTP status malformed Result VM-native matrix passed",
            "status malformed runner completion marker")
    print("PASS: libuv HTTP client terminal result conversion is bounded and evidence-covered")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
