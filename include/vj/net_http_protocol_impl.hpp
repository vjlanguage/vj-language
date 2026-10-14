#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vj::net {

inline constexpr size_t VJ_HTTP_MAX_REQUEST_LINE_BYTES = 8 * 1024;
inline constexpr size_t VJ_HTTP_MAX_STATUS_LINE_BYTES = 8 * 1024;
inline constexpr size_t VJ_HTTP_MAX_HEADER_BYTES = 32 * 1024;
inline constexpr size_t VJ_HTTP_MAX_HEADER_COUNT = 100;
inline constexpr size_t VJ_HTTP_MAX_HEADER_NAME_BYTES = 256;
inline constexpr size_t VJ_HTTP_MAX_HEADER_VALUE_BYTES = 8 * 1024;
inline constexpr size_t VJ_HTTP_MAX_BODY_BYTES = 1024 * 1024;
inline constexpr size_t VJ_HTTP_MAX_CHUNK_FRAMING_BYTES = 64 * 1024;
inline constexpr size_t VJ_HTTP_MAX_TRAILER_BYTES = 8 * 1024;
inline constexpr size_t VJ_HTTP_MAX_TRAILER_COUNT = 32;

enum class VjHttpParseState : std::uint8_t {
    NeedMore,
    Complete,
    Failed,
};

enum class VjHttpParseError : std::uint8_t {
    None,
    HeaderTooLarge,
    RequestLineTooLarge,
    StatusLineTooLarge,
    MalformedRequestLine,
    MalformedStatusLine,
    UnsupportedVersion,
    InvalidMethod,
    InvalidTarget,
    InvalidLineEnding,
    TooManyHeaders,
    InvalidHeaderName,
    InvalidHeaderValue,
    HeaderFieldTooLarge,
    MissingHost,
    DuplicateHost,
    InvalidContentLength,
    ConflictingMessageLength,
    InvalidStatusCode,
    InvalidReasonPhrase,
    InvalidNoBodyFraming,
};

enum class VjHttpBodyError : std::uint8_t {
    None,
    ConflictingFraming,
    BodyTooLarge,
    FramingTooLarge,
    MalformedChunkSize,
    MalformedChunkTerminator,
    TrailerTooLarge,
    TooManyTrailers,
    InvalidTrailer,
    ForbiddenTrailer,
    TruncatedBody,
};

struct VjHttpProtocolHeader {
    std::string name;
    std::string value;
};

struct VjHttpRequestHead {
    std::string method;
    std::string target;
    int version_major = 1;
    int version_minor = 1;
    std::vector<VjHttpProtocolHeader> headers;
    std::optional<size_t> content_length;
    bool chunked = false;
    bool keep_alive = true;
};

struct VjHttpResponseHead {
    int version_major = 1;
    int version_minor = 1;
    int status_code = 200;
    std::string reason;
    std::vector<VjHttpProtocolHeader> headers;
    std::optional<size_t> content_length;
    bool chunked = false;
    bool keep_alive = true;
    bool no_body = false;
};

class VjHttpRequestHeadParser {
public:
    VjHttpParseState feed(const void* data, size_t size);
    bool reset();
    [[nodiscard]] VjHttpParseState state() const { return state_; }
    [[nodiscard]] VjHttpParseError error() const { return error_; }
    [[nodiscard]] const VjHttpRequestHead& head() const { return head_; }
    [[nodiscard]] std::string_view remainder() const { return remainder_; }

private:
    bool fail(VjHttpParseError error);
    bool parse_complete_head(size_t end);

    VjHttpParseState state_ = VjHttpParseState::NeedMore;
    VjHttpParseError error_ = VjHttpParseError::None;
    std::string buffer_;
    std::string remainder_;
    VjHttpRequestHead head_;
};

class VjHttpResponseHeadParser {
public:
    VjHttpParseState feed(const void* data, size_t size);
    bool reset();
    [[nodiscard]] VjHttpParseState state() const { return state_; }
    [[nodiscard]] VjHttpParseError error() const { return error_; }
    [[nodiscard]] const VjHttpResponseHead& head() const { return head_; }
    [[nodiscard]] std::string_view remainder() const { return remainder_; }

private:
    bool fail(VjHttpParseError error);
    bool parse_complete_head(size_t end);

    VjHttpParseState state_ = VjHttpParseState::NeedMore;
    VjHttpParseError error_ = VjHttpParseError::None;
    std::string buffer_;
    std::string remainder_;
    VjHttpResponseHead head_;
};

class VjHttpBodyDecoder {
public:
    explicit VjHttpBodyDecoder(
        const VjHttpRequestHead& head,
        size_t max_body_bytes = VJ_HTTP_MAX_BODY_BYTES);
    explicit VjHttpBodyDecoder(
        const VjHttpResponseHead& head,
        size_t max_body_bytes = VJ_HTTP_MAX_BODY_BYTES);
    VjHttpParseState feed(const void* data, size_t size);
    VjHttpParseState finish();
    bool reset(const VjHttpRequestHead& head);
    bool reset(const VjHttpResponseHead& head);
    [[nodiscard]] VjHttpParseState state() const { return state_; }
    [[nodiscard]] VjHttpBodyError error() const { return error_; }
    [[nodiscard]] std::string_view body() const {
        return state_ == VjHttpParseState::Complete ? std::string_view(body_) : std::string_view{};
    }
    [[nodiscard]] const std::vector<VjHttpProtocolHeader>& trailers() const {
        return trailers_;
    }
    [[nodiscard]] std::string_view remainder() const { return remainder_; }

private:
    enum class ChunkState : std::uint8_t {
        SizeLine,
        Data,
        Trailers,
    };
    bool fail_body(VjHttpBodyError error);
    bool reset_framing(
        std::optional<size_t> content_length, bool chunked, bool no_body,
        bool until_eof);
    void initialize_framing();
    void process_chunked();

    VjHttpParseState state_ = VjHttpParseState::NeedMore;
    VjHttpBodyError error_ = VjHttpBodyError::None;
    size_t max_body_bytes_ = VJ_HTTP_MAX_BODY_BYTES;
    std::optional<size_t> content_length_;
    bool chunked_ = false;
    bool no_body_ = false;
    bool until_eof_ = false;
    ChunkState chunk_state_ = ChunkState::SizeLine;
    size_t current_chunk_size_ = 0;
    size_t framing_bytes_ = 0;
    size_t trailer_bytes_ = 0;
    std::string pending_;
    std::string body_;
    std::vector<VjHttpProtocolHeader> trailers_;
    std::string remainder_;
};

bool net_http_serialize_request_head_impl(
    const VjHttpRequestHead& head, std::string* output);
bool net_http_serialize_response_head_impl(
    const VjHttpResponseHead& head, std::string* output);
/** Serialize an already-formatted native response header block without
 * materializing protocol header objects. The block must contain one header
 * per line and must not contain message-framing headers. */
bool net_http_serialize_response_head_raw_impl(
    int status_code, int version_minor, std::string_view headers,
    bool keep_alive, size_t body_size, std::string* output);

} // namespace vj::net
