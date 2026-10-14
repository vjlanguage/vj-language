#pragma once

/**
 * @file http_view.hpp
 * @brief C++20 views and ownership contracts for the HTTP ABI.
 */

#include "vj/http.hpp"

#include <cstddef>
#include <type_traits>
#include <utility>

namespace vj {

enum class HttpMethod : int {
    get = VJ_HTTP_GET,
    post = VJ_HTTP_POST,
    put = VJ_HTTP_PUT,
    delete_method = VJ_HTTP_DELETE,
    head = VJ_HTTP_HEAD,
    options = VJ_HTTP_OPTIONS,
    patch = VJ_HTTP_PATCH,
};

template <typename T, void (*Destroy)(T*)>
class HttpHandleGuard {
   public:
    explicit HttpHandleGuard(T* handle = nullptr) noexcept : handle_(handle) {}
    ~HttpHandleGuard() noexcept { reset(); }

    HttpHandleGuard(const HttpHandleGuard&) = delete;
    HttpHandleGuard& operator=(const HttpHandleGuard&) = delete;
    HttpHandleGuard(HttpHandleGuard&& other) noexcept : handle_(other.release()) {}

    HttpHandleGuard& operator=(HttpHandleGuard&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return handle_ != nullptr; }
    [[nodiscard]] T* get() const noexcept { return handle_; }
    [[nodiscard]] T* release() noexcept { return std::exchange(handle_, nullptr); }

    void reset(T* handle = nullptr) noexcept {
        if (handle_ != nullptr) {
            Destroy(handle_);
        }
        handle_ = handle;
    }

   private:
    T* handle_;
};

class HttpHeadersView {
   public:
    explicit HttpHeadersView(const VjHttpHeaders* headers) noexcept : headers_(headers) {}
    [[nodiscard]] explicit operator bool() const noexcept { return headers_ != nullptr; }
    [[nodiscard]] const VjHttpHeaders* get() const noexcept { return headers_; }
    [[nodiscard]] std::size_t count() const noexcept { return headers_ ? headers_->count : 0; }
    [[nodiscard]] bool has(const char* name) const noexcept {
        return headers_ && vj_http_headers_has(headers_, name);
    }
    [[nodiscard]] const char* get_value(const char* name) const noexcept {
        return headers_ ? vj_http_headers_get(headers_, name) : nullptr;
    }

   private:
    const VjHttpHeaders* headers_;
};

class UrlView {
   public:
    explicit UrlView(const VjUrl* url) noexcept : url_(url) {}
    [[nodiscard]] explicit operator bool() const noexcept { return url_ != nullptr; }
    [[nodiscard]] const VjUrl* get() const noexcept { return url_; }
    [[nodiscard]] const char* scheme() const noexcept { return url_ ? url_->scheme : nullptr; }
    [[nodiscard]] const char* host() const noexcept { return url_ ? url_->host : nullptr; }
    [[nodiscard]] int port() const noexcept { return url_ ? url_->port : 0; }
    [[nodiscard]] const char* path() const noexcept { return url_ ? url_->path : nullptr; }
    [[nodiscard]] const char* query() const noexcept { return url_ ? url_->query : nullptr; }
    [[nodiscard]] const char* fragment() const noexcept { return url_ ? url_->fragment : nullptr; }

   private:
    const VjUrl* url_;
};

class QueryParamsView {
   public:
    explicit QueryParamsView(const VjQueryParams* params) noexcept : params_(params) {}
    [[nodiscard]] explicit operator bool() const noexcept { return params_ != nullptr; }
    [[nodiscard]] const VjQueryParams* get() const noexcept { return params_; }
    [[nodiscard]] std::size_t count() const noexcept { return params_ ? params_->count : 0; }
    [[nodiscard]] const char* get_value(const char* key) const noexcept {
        return params_ ? vj_query_get(params_, key) : nullptr;
    }

   private:
    const VjQueryParams* params_;
};

class HttpRequestView {
   public:
    explicit HttpRequestView(const VjHttpRequest* request) noexcept : request_(request) {}
    [[nodiscard]] explicit operator bool() const noexcept { return request_ != nullptr; }
    [[nodiscard]] const VjHttpRequest* get() const noexcept { return request_; }
    [[nodiscard]] HttpMethod method() const noexcept {
        return request_ ? static_cast<HttpMethod>(request_->method) : HttpMethod::get;
    }
    [[nodiscard]] const char* url() const noexcept { return request_ ? request_->url : nullptr; }
    [[nodiscard]] const char* body() const noexcept { return request_ ? request_->body : nullptr; }
    [[nodiscard]] std::size_t body_length() const noexcept { return request_ ? request_->body_len : 0; }
    [[nodiscard]] HttpHeadersView headers() const noexcept {
        return HttpHeadersView(request_ ? request_->headers : nullptr);
    }

   private:
    const VjHttpRequest* request_;
};

class HttpResponseView {
   public:
    explicit HttpResponseView(const VjHttpResponse* response) noexcept : response_(response) {}
    [[nodiscard]] explicit operator bool() const noexcept { return response_ != nullptr; }
    [[nodiscard]] const VjHttpResponse* get() const noexcept { return response_; }
    [[nodiscard]] int status_code() const noexcept { return response_ ? response_->status_code : 0; }
    [[nodiscard]] bool successful() const noexcept {
        return status_code() >= 200 && status_code() < 300;
    }
    [[nodiscard]] const char* body() const noexcept {
        return response_ ? vj_http_response_body_string(response_) : nullptr;
    }
    [[nodiscard]] const char* error() const noexcept { return response_ ? response_->error : nullptr; }
    [[nodiscard]] HttpHeadersView headers() const noexcept {
        return HttpHeadersView(response_ ? response_->headers : nullptr);
    }

   private:
    const VjHttpResponse* response_;
};

using HttpHeadersGuard = HttpHandleGuard<VjHttpHeaders, &vj_http_headers_free>;
using UrlGuard = HttpHandleGuard<VjUrl, &vj_url_free>;
using QueryParamsGuard = HttpHandleGuard<VjQueryParams, &vj_query_free>;
using HttpRequestGuard = HttpHandleGuard<VjHttpRequest, &vj_http_request_free>;
using HttpResponseGuard = HttpHandleGuard<VjHttpResponse, &vj_http_response_free>;
using HttpServerGuard = HttpHandleGuard<VjHttpServer, &vj_http_server_free>;

static_assert(!std::is_copy_constructible_v<HttpHeadersGuard>);
static_assert(std::is_move_constructible_v<HttpHeadersGuard>);
static_assert(!std::is_copy_constructible_v<UrlGuard>);
static_assert(!std::is_copy_constructible_v<QueryParamsGuard>);
static_assert(!std::is_copy_constructible_v<HttpRequestGuard>);
static_assert(!std::is_copy_constructible_v<HttpResponseGuard>);
static_assert(!std::is_copy_constructible_v<HttpServerGuard>);
static_assert(std::is_trivially_copyable_v<HttpHeadersView>);
static_assert(std::is_trivially_copyable_v<UrlView>);
static_assert(std::is_trivially_copyable_v<HttpRequestView>);
static_assert(std::is_trivially_copyable_v<HttpResponseView>);

}  // namespace vj
