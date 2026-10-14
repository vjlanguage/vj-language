#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <new>
#include <exception>
#include <string>
#include <string_view>
#include <tuple>

namespace vj::engine::cpp {
struct HttpRateLimitDecision {
    bool allowed;
    std::int64_t remaining;
    std::int64_t retry_after_milliseconds;
};
// Single scheduler-thread owner. Windows begin with the first request. An
// ordered deadline index expires idle clients without scanning live buckets.
class HttpRateLimitStore final {
    using Key = std::tuple<std::string, std::string, std::int64_t>;
    struct Bucket { std::uint64_t deadline; std::int64_t count; };
    using Buckets = std::map<Key, Bucket>;
    using Deadlines = std::multimap<std::uint64_t, Key>;
public:
    // The serialized owner outlives this lease. No bucket/clock mutation occurs
    // until commit; result allocation can fail without consuming a request.
    class Prepared final {
        friend class HttpRateLimitStore;
        HttpRateLimitStore& owner_;
        Buckets buckets_;
        Deadlines deadlines_;
        Buckets::iterator existing_;
        HttpRateLimitDecision decision_{};
        std::uint64_t now_;
        bool committed_ = false;
        Prepared(HttpRateLimitStore& owner, std::uint64_t now)
            : owner_(owner), existing_(owner.buckets_.end()), now_(now) { owner_.preparing_ = true; }
    public:
        Prepared(const Prepared&) = delete;
        Prepared(Prepared&& other) noexcept
            : owner_(other.owner_), buckets_(std::move(other.buckets_)), deadlines_(std::move(other.deadlines_)),
              existing_(other.existing_), decision_(other.decision_), now_(other.now_), committed_(other.committed_) {
            other.committed_ = true;
        }
        ~Prepared() { if (!committed_) owner_.preparing_ = false; }
        const HttpRateLimitDecision& decision() const noexcept { return decision_; }
        void commit() noexcept {
            if (committed_) return;
            if (!owner_.preparing_) std::terminate();
            while (!owner_.deadlines_.empty() && owner_.deadlines_.begin()->first <= now_) {
                owner_.buckets_.erase(owner_.deadlines_.begin()->second);
                owner_.deadlines_.erase(owner_.deadlines_.begin());
            }
            if (existing_ != owner_.buckets_.end() && decision_.allowed) ++existing_->second.count;
            owner_.buckets_.merge(buckets_);
            owner_.deadlines_.merge(deadlines_);
            owner_.last_now_ = now_;
            owner_.preparing_ = false;
            committed_ = true;
        }
    };
    std::optional<Prepared> prepare_consume(std::string_view scope,
        std::string_view remote, std::int64_t window, std::int64_t maximum,
        std::string& error) {
        const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        if (now < 0) { error = "Monotonic clock is outside supported range"; return {}; }
        return prepare_consume_at(scope, remote, window, maximum, static_cast<std::uint64_t>(now), error);
    }
    std::optional<Prepared> prepare_consume_at(std::string_view scope,
        std::string_view remote, std::int64_t window, std::int64_t maximum,
        std::uint64_t now, std::string& error) {
        error.clear();
        if (preparing_ || window <= 0 || maximum < 0 || (last_now_ && now < *last_now_) ||
            static_cast<std::uint64_t>(window) > std::numeric_limits<std::uint64_t>::max() - now) {
            error = "Invalid fixed-window rate limit, busy owner or nonmonotonic clock"; return {}; }
        try {
            Prepared prepared(*this, now);
            // Window duration belongs to identity; expired owners are replaced
            // only at commit. Map node transfer commits without allocation.
            Key key{std::string(scope), std::string(remote), window};
            auto found = buckets_.find(key);
            const bool existing = found != buckets_.end() && found->second.deadline > now;
            const auto deadline = existing ? found->second.deadline : now + static_cast<std::uint64_t>(window);
            const auto count = existing ? found->second.count : 0;
            prepared.decision_ = count >= maximum
                ? HttpRateLimitDecision{false, 0, static_cast<std::int64_t>(deadline - now)}
                : HttpRateLimitDecision{true, maximum - count - 1, 0};
            if (existing) prepared.existing_ = found;
            else {
                prepared.deadlines_.emplace(deadline, key);
                prepared.buckets_.emplace(std::move(key), Bucket{deadline, prepared.decision_.allowed ? 1 : 0});
            }
            return std::optional<Prepared>{std::move(prepared)};
        } catch (const std::bad_alloc&) {
            error = "Rate limit decision preparation allocation failed"; return {};
        }
    }
    std::optional<HttpRateLimitDecision> consume(std::string_view scope,
        std::string_view remote, std::int64_t window, std::int64_t maximum,
        std::string& error) {
        auto prepared = prepare_consume(scope, remote, window, maximum, error);
        if (!prepared) return std::nullopt;
        const auto decision = prepared->decision(); prepared->commit(); return decision;
    }
    // Clock injection uses the same prepared operation as product consume.
    std::optional<HttpRateLimitDecision> consume_at(std::string_view scope,
        std::string_view remote, std::int64_t window, std::int64_t maximum,
        std::uint64_t now, std::string& error) {
        auto prepared = prepare_consume_at(scope, remote, window, maximum, now, error);
        if (!prepared) return std::nullopt;
        const auto decision = prepared->decision(); prepared->commit(); return decision;
    }
    std::size_t active_bucket_count() const noexcept { return buckets_.size(); }
private:
    Buckets buckets_;
    Deadlines deadlines_;
    bool preparing_ = false;
    std::optional<std::uint64_t> last_now_;
};
} // namespace vj::engine::cpp
