#pragma once
#include <array>
#include <condition_variable>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <thread>

namespace vj::engine::cpp {

// One service owns the thread; capabilities retain only its lifetime-safe
// mailbox. Records represent database state, never source capability wrappers.
class SqliteCleanupQueue final {
public:
    enum class Result { Retained, Retired };
    class Record {
    public:
        virtual ~Record() = default;
        // Host-side transition only: no SQLite calls, allocation or waiting.
        virtual void request_shutdown() noexcept = 0;
        // SQLite cleanup and the phase outcome belong to this worker only.
        // Retired certifies that no native handle or cleanup obligation remains.
        virtual Result perform_cleanup() noexcept = 0;
        // Return only errors without a retained explicit-close task observer.
        virtual int unobserved_cleanup_error() noexcept { return 0; }
    };
private:
    static constexpr std::size_t capacity = 64;
    static constexpr std::size_t none = capacity;
    struct Slot {
        std::shared_ptr<Record> record;
        std::uint64_t generation = 0;
        std::size_t next = none;
        bool queued = false;
        bool running = false;
        bool repeat = false;
        bool requested = false;
    };
    struct Mailbox {
        std::mutex mutex;
        std::condition_variable ready;
        std::array<Slot, capacity> slots{};
        std::size_t head = none, tail = none, reserved = 0;
        bool stopping = false, joined = false;
        int first_error = 0;
        std::uint64_t failed_records = 0;
        void (*notify)(void*) noexcept = nullptr;
        void* context = nullptr;
        void retain_error(int error) noexcept {
            if (!error) return;
            if (!first_error) first_error = error;
            if (failed_records != std::numeric_limits<std::uint64_t>::max()) ++failed_records;
        }
        void enqueue(std::size_t index) noexcept {
            auto& slot = slots[index];
            if (slot.running) { slot.repeat = true; return; }
            if (slot.queued) return;
            slot.queued = true; slot.next = none;
            if (tail == none) head = index;
            else slots[tail].next = index;
            tail = index;
        }
    };
public:
    class Reservation final {
        friend class SqliteCleanupQueue;
        std::shared_ptr<Mailbox> mailbox_;
        std::size_t index_ = none;
        std::uint64_t generation_ = 0;
        Reservation(std::shared_ptr<Mailbox> mailbox, std::size_t index,
            std::uint64_t generation) noexcept
            : mailbox_(std::move(mailbox)), index_(index), generation_(generation) {}
    public:
        Reservation() = default;
        explicit operator bool() const noexcept { return bool(mailbox_); }
        // No destructor cleanup: dropping a token cannot release native state.
        // The mailbox keeps the record until the worker acknowledges retirement.
        bool request() const noexcept {
            if (!mailbox_) return false;
            std::lock_guard lock(mailbox_->mutex);
            auto& slot = mailbox_->slots[index_];
            if (mailbox_->joined || !slot.record || slot.generation != generation_) return false;
            slot.requested = true; mailbox_->enqueue(index_); mailbox_->ready.notify_one();
            return true;
        }
        void report_unobserved(int error) const noexcept {
            if (!mailbox_ || !error) return;
            std::lock_guard lock(mailbox_->mutex); mailbox_->retain_error(error);
        }
        // Only the pre-open owner may cancel; it must have no native handle and
        // must never have requested cleanup. State destruction occurs unlocked.
        bool cancel_unopened() const noexcept {
            if (!mailbox_) return false;
            std::shared_ptr<Record> released;
            {
                std::lock_guard lock(mailbox_->mutex);
                auto& slot = mailbox_->slots[index_];
                if (!slot.record || slot.generation != generation_ || slot.queued || slot.running || slot.requested || mailbox_->stopping)
                    return false;
                released = std::move(slot.record); --mailbox_->reserved;
                mailbox_->ready.notify_one();
            }
            return true;
        }
    };

    SqliteCleanupQueue(void (*notify)(void*) noexcept = nullptr, void* context = nullptr)
        : mailbox_(std::make_shared<Mailbox>()) {
        mailbox_->notify = notify; mailbox_->context = context;
        worker_ = std::thread([mailbox = mailbox_] { work(*mailbox); });
    }
    SqliteCleanupQueue(const SqliteCleanupQueue&) = delete;
    SqliteCleanupQueue& operator=(const SqliteCleanupQueue&) = delete;
    Reservation reserve(std::shared_ptr<Record> record) noexcept {
        if (!record) return {};
        std::lock_guard lock(mailbox_->mutex);
        if (mailbox_->stopping || mailbox_->reserved == capacity) return {};
        for (const auto& slot : mailbox_->slots) if (slot.record == record) return {};
        for (std::size_t i = 0; i < capacity; ++i) {
            auto& slot = mailbox_->slots[i];
            if (slot.record || slot.generation == std::numeric_limits<std::uint64_t>::max()) continue;
            ++slot.generation; slot.requested = false; slot.record = std::move(record); ++mailbox_->reserved;
            return Reservation(mailbox_, i, slot.generation);
        }
        return {};
    }
    struct Outcome { int first_error; std::uint64_t failed_records; };
    Outcome outcome() const noexcept {
        std::lock_guard lock(mailbox_->mutex);
        return {mailbox_->first_error,mailbox_->failed_records};
    }
    // Only queued/running phases count; an idle live pool is not pending work.
    bool pending_work() const noexcept {
        std::lock_guard lock(mailbox_->mutex);
        for(const auto& slot:mailbox_->slots)if(slot.queued || slot.running || slot.repeat)return true;
        return false;
    }
    std::size_t reserved() const noexcept {
        std::lock_guard lock(mailbox_->mutex); return mailbox_->reserved;
    }
    // The service must drain/release statement and transaction leases while
    // cleanup is still live. Records can retain themselves awaiting those
    // acknowledgments; their lease owners request another cleanup phase.
    void stop() noexcept {
        std::lock_guard stopping(stop_mutex_);
        if (!worker_.joinable()) return;
        if (worker_.get_id() == std::this_thread::get_id()) std::terminate();
        std::array<std::shared_ptr<Record>, capacity> records{};
        std::array<Reservation, capacity> reservations{};
        {
            std::lock_guard lock(mailbox_->mutex);
            mailbox_->stopping = true;
            for (std::size_t i = 0; i < capacity; ++i) if (mailbox_->slots[i].record) {
                records[i] = mailbox_->slots[i].record;
                reservations[i] = Reservation(mailbox_, i, mailbox_->slots[i].generation);
            }
        }
        for (std::size_t i = 0; i < capacity; ++i) if (records[i]) {
            records[i]->request_shutdown(); (void)reservations[i].request();
        }
        mailbox_->ready.notify_all();
        worker_.join();
        std::lock_guard lock(mailbox_->mutex);
        mailbox_->joined = true; mailbox_->notify = nullptr; mailbox_->context = nullptr;
    }
    ~SqliteCleanupQueue() { stop(); }
private:
    static void work(Mailbox& mailbox) noexcept {
        for (;;) {
            std::shared_ptr<Record> record;
            std::size_t index;
            std::uint64_t generation;
            {
                std::unique_lock lock(mailbox.mutex);
                mailbox.ready.wait(lock, [&] {
                    return mailbox.head != none || (mailbox.stopping && mailbox.reserved == 0);
                });
                if (mailbox.head == none) return;
                index = mailbox.head; auto& slot = mailbox.slots[index];
                mailbox.head = slot.next;
                if (mailbox.head == none) mailbox.tail = none;
                slot.next = none; slot.queued = false; slot.running = true;
                record = slot.record; generation = slot.generation;
            }
            const auto result = record->perform_cleanup();
            const int error = result == Result::Retired ? record->unobserved_cleanup_error() : 0;
            {
                std::lock_guard lock(mailbox.mutex);
                auto& slot = mailbox.slots[index];
                if (!slot.running || slot.generation != generation || slot.record != record)
                    std::terminate();
                slot.running = false;
                if (result == Result::Retired) {
                    mailbox.retain_error(error);
                    slot.record.reset(); slot.repeat = false; --mailbox.reserved;
                    mailbox.ready.notify_one();
                } else if (slot.repeat) {
                    slot.repeat = false; mailbox.enqueue(index);
                }
            }
            // The retained local reference prevents a record destructor from
            // running under the mailbox lock. Notification is worker-only;
            // stop joins this worker before clearing a borrowed callback.
            if (mailbox.notify) mailbox.notify(mailbox.context);
        }
    }
    std::shared_ptr<Mailbox> mailbox_;
    std::thread worker_;
    std::mutex stop_mutex_;
};
} // namespace vj::engine::cpp
