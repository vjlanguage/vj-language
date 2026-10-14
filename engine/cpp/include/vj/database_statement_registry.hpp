#pragma once
#include <cstdint>
#include <exception>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace vj::engine::cpp {
// Execution-owner-only diagnostic registry. One staged admission at a time.
class DatabaseStatementRegistry final {
    using Entries = std::map<std::string, std::uint64_t, std::less<>>;
public:
    enum class Error { None, ActiveReservation, Capacity, Allocation };
    class Reservation final {
        friend class DatabaseStatementRegistry;
        DatabaseStatementRegistry* owner_;
        Entries::iterator entry_;
        bool inserted_;
        Reservation(DatabaseStatementRegistry& owner, Entries::iterator entry, bool inserted) noexcept
            : owner_(&owner), entry_(entry), inserted_(inserted) {}
    public:
        Reservation(const Reservation&) = delete;
        Reservation& operator=(const Reservation&) = delete;
        Reservation& operator=(Reservation&&) = delete;
        Reservation(Reservation&& other) noexcept
            : owner_(std::exchange(other.owner_, nullptr)), entry_(other.entry_), inserted_(other.inserted_) {}
        ~Reservation() {
            if (!owner_) return;
            if (inserted_) {
                owner_->bytes_ -= entry_->first.size();
                owner_->entries_.erase(entry_);
            }
            owner_->active_ = false;
        }
        std::uint64_t commit() noexcept {
            if (!owner_) std::terminate();
            const auto id = entry_->second;
            if (inserted_) ++owner_->next_;
            owner_->active_ = false;
            owner_ = nullptr;
            return id;
        }
    };
    explicit DatabaseStatementRegistry(std::size_t count_limit = 4096,
        std::size_t byte_limit = 8 * 1024 * 1024) noexcept
        : count_limit_(count_limit), byte_limit_(byte_limit) {}
    DatabaseStatementRegistry(const DatabaseStatementRegistry&) = delete;
    DatabaseStatementRegistry& operator=(const DatabaseStatementRegistry&) = delete;
    DatabaseStatementRegistry(DatabaseStatementRegistry&&) = delete;
    DatabaseStatementRegistry& operator=(DatabaseStatementRegistry&&) = delete;
    ~DatabaseStatementRegistry() { if (active_) std::terminate(); }
    std::optional<Reservation> prepare(std::string_view sql, Error& error) noexcept {
        error = Error::None;
        if (active_) { error = Error::ActiveReservation; return {}; }
        auto found = entries_.find(sql);
        if (found != entries_.end()) {
            active_ = true;
            return Reservation(*this, found, false);
        }
        if (entries_.size() >= count_limit_ || sql.size() > byte_limit_ - bytes_ ||
            next_ == std::numeric_limits<std::uint64_t>::max()) {
            error = Error::Capacity; return {};
        }
        try {
            auto [entry, inserted] = entries_.emplace(std::string(sql), next_);
            if (!inserted) std::terminate();
            bytes_ += sql.size(); active_ = true;
            return Reservation(*this, entry, true);
        } catch (...) { error = Error::Allocation; return {}; }
    }
    const Entries& entries() const noexcept { return entries_; }
    std::size_t bytes() const noexcept { return bytes_; }
    bool complete() const noexcept { return !active_; }
private:
    Entries entries_;
    std::size_t count_limit_, byte_limit_, bytes_ = 0;
    std::uint64_t next_ = 1;
    bool active_ = false;
};
}
