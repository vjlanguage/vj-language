/**
 * @file task_libuv.cpp
 * @brief libuv timer, threadpool, and TCP/UDP loopback bridge for std.task.
 *
 * Phase A: timers. Phase B: threadpool integer results (no VJ on workers).
 * Phase C: TCP/UDP loopback probes proving libuv network path admission.
 *
 * Source: third_party/vendor/libuv (git submodule). Never Homebrew/system uv.
 */

#include "stdlib/task_libuv.hpp"
#include "vj/runtime/diagnostic_config.hpp"

#include "vj/async.hpp"
#include "vj/event_loop.hpp"
#include "vj/runtime/event_loop_impl.hpp"
#include "vj/task_libuv_impl.hpp"
#include "vj/vm.hpp"
#include "vm/vm_context_internal.hpp"
#include "vj/runtime_shutdown_control_impl.hpp"

#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <memory>
#include <new>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <vector>

#define vj_task_uv_available vj_task_uv_available_impl
#define vj_task_uv_start_work vj_task_uv_start_work_impl
#define vj_task_uv_start_work_with_deadline vj_task_uv_start_work_with_deadline_impl
#define vj_task_uv_start_timer vj_task_uv_start_timer_impl
#define vj_task_uv_start_pool_result vj_task_uv_start_pool_result_impl
#define vj_task_uv_start_tcp_loopback vj_task_uv_start_tcp_loopback_impl
#define vj_task_uv_start_udp_loopback vj_task_uv_start_udp_loopback_impl
#define vj_task_uv_cancel_for_future vj_task_uv_cancel_for_future_impl
#define vj_task_uv_detach_future vj_task_uv_detach_future_impl
#define vj_task_uv_begin_shutdown_vm vj_task_uv_begin_shutdown_vm_impl
#define vj_task_uv_cleanup_vm vj_task_uv_cleanup_vm_impl
#define vj_task_uv_pump vj_task_uv_pump_impl
#define vj_task_uv_loop_alive vj_task_uv_loop_alive_impl
#define vj_task_uv_schedule_timeout vj_task_uv_schedule_timeout_impl
#define vj_task_uv_schedule_timeout_handle vj_task_uv_schedule_timeout_handle_impl
#define vj_task_uv_cancel_timeout_handle vj_task_uv_cancel_timeout_handle_impl
#define vj_task_uv_schedule_immediate vj_task_uv_schedule_immediate_impl
#define vj_task_uv_run_once vj_task_uv_run_once_impl
#define vj_task_uv_run_once_for vj_task_uv_run_once_for_impl
#define vj_task_uv_wakeup_for_vm vj_task_uv_wakeup_for_vm_impl
#define vj_task_uv_register_realm_resource vj_task_uv_register_realm_resource_impl
#define vj_task_uv_unregister_realm_resource vj_task_uv_unregister_realm_resource_impl
#define vj_task_uv_has_open_owner_realm vj_task_uv_has_open_owner_realm_impl
#define vj_task_uv_with_open_owner_realm vj_task_uv_with_open_owner_realm_impl
#define vj_task_uv_with_closing_owner_realm vj_task_uv_with_closing_owner_realm_impl
#define vj_task_uv_with_owner_callback_realm vj_task_uv_with_owner_callback_realm_impl
#define vj_task_uv_complete_realm_handle_close vj_task_uv_complete_realm_handle_close_impl
#define vj_task_uv_complete_realm_request vj_task_uv_complete_realm_request_impl
#define vj_task_uv_set_wakeup_lease_hook vj_task_uv_set_wakeup_lease_hook_impl
#define vj_task_uv_realm_count vj_task_uv_realm_count_impl
#define vj_task_uv_ledger_stats vj_task_uv_ledger_stats_impl
#define vj_task_uv_fail_next vj_task_uv_fail_next_impl

#ifdef VJ_HAS_LIBUV
#include <uv.h>
#ifndef _WIN32
#include <arpa/inet.h> // NOLINT(misc-include-cleaner): POSIX byte-order API.
#include <netinet/in.h>
#include <sys/socket.h>
#endif
#endif

namespace vj::stdlib {

namespace {

#ifdef VJ_HAS_LIBUV

struct TimerRecord {
    uv_timer_t handle{};
    VjPromise* promise = nullptr;
    VjFuture* future = nullptr;
    uint64_t value_bits = 0;
    bool armed = false;
    bool closing = false;
    VjVM* owner_vm = nullptr;
    struct UvRealm* realm = nullptr;
};

struct CallbackTimerRecord {
    uv_timer_t handle{};
    VjTaskUvCallbackFn fn = nullptr;
    void* user_data = nullptr;
    bool closing = false;
    VjVM* owner_vm = nullptr;
    struct UvRealm* realm = nullptr;
};

struct BoundedRunTimerRecord {
    uv_timer_t handle{};
    bool closed = false;
    struct UvRealm* realm = nullptr;
};

struct ImmediateRecord {
    uv_check_t check{};
    uv_idle_t idle{};
    VjTaskUvCallbackFn fn = nullptr;
    void* user_data = nullptr;
    bool closing = false;
    int pending_closes = 0;
    VjVM* owner_vm = nullptr;
    struct UvRealm* realm = nullptr;
};

struct WorkRecord {
    uv_work_t req{};
    uv_timer_t deadline_timer{};
    VjPromise* promise = nullptr;
    VjFuture* future = nullptr;
    uint64_t value_bits = 0;
    bool cancelled = false;
    bool closing = false;
    bool work_finished = false;
    bool deadline_timer_initialized = false;
    bool deadline_timer_closing = false;
    bool deadline_expired = false;
    bool work_slot_reserved = false;
    bool dedicated_executor = false;
    VjTaskUvWorkFn work = nullptr;
    VjTaskUvWorkAfterFn after = nullptr;
    VjTaskUvWorkDestroyFn destroy = nullptr;
    void* user_data = nullptr;
    VjVM* owner_vm = nullptr;
    struct UvRealm* realm = nullptr;
};

struct UvRealm;
void complete_work_on_owner(WorkRecord* record, uv_req_t* request, int status);

struct TcpLoopbackRecord {
    uv_tcp_t server{};
    uv_tcp_t client{};
    uv_tcp_t peer{};
    uv_connect_t connect_req{};
    VjPromise* promise = nullptr;
    VjFuture* future = nullptr;
    uint64_t value_bits = 0;
    bool cancelled = false;
    bool settled = false;
    bool peer_live = false;
    int pending_closes = 0;
    int pending_requests = 0;
    VjVM* owner_vm = nullptr;
    struct UvRealm* realm = nullptr;
};

struct UdpLoopbackRecord {
    uv_udp_t server{};
    uv_udp_t client{};
    uv_udp_send_t send_req{};
    char payload[1]{'x'};
    VjPromise* promise = nullptr;
    VjFuture* future = nullptr;
    uint64_t value_bits = 0;
    bool cancelled = false;
    bool settled = false;
    int pending_closes = 0;
    int pending_requests = 0;
    VjVM* owner_vm = nullptr;
    struct UvRealm* realm = nullptr;
};

struct PromiseSettlement {
    VjPromise* promise = nullptr;
    uint64_t value_bits = 0;
    VjVM* owner_vm = nullptr;
};

struct UvLedgerTotals {
    std::atomic<size_t> handles_registered{0};
    std::atomic<size_t> handles_closed{0};
    std::atomic<size_t> requests_registered{0};
    std::atomic<size_t> requests_completed{0};
    std::atomic<size_t> duplicate_close_requests{0};
};

struct UvWorkAdmission {
    std::atomic<size_t> pending{0};
    std::atomic<size_t> submitted{0};
    std::atomic<size_t> completed{0};
    std::atomic<size_t> rejected_saturated{0};
    std::atomic<size_t> deadline_expired{0};
};

UvLedgerTotals& uv_ledger_totals() {
    static UvLedgerTotals totals;
    return totals;
}

UvWorkAdmission& uv_work_admission() {
    // These counters are process diagnostics and may be read by a native
    // shutdown callback after ordinary function-static destruction begins.
    static auto* const admission = new UvWorkAdmission();
    return *admission;
}

bool reserve_uv_work_slot() {
    UvWorkAdmission& admission = uv_work_admission();
    size_t pending = admission.pending.load(std::memory_order_acquire);
    while (pending < VJ_TASK_UV_WORK_QUEUE_CAPACITY) {
        if (admission.pending.compare_exchange_weak(
                pending, pending + 1, std::memory_order_acq_rel,
                std::memory_order_acquire)) {
            return true;
        }
    }
    admission.rejected_saturated.fetch_add(1, std::memory_order_relaxed);
    return false;
}

void release_uv_work_slot(WorkRecord* record, bool completed) {
    if (!record || !record->work_slot_reserved) return;
    record->work_slot_reserved = false;
    UvWorkAdmission& admission = uv_work_admission();
    admission.pending.fetch_sub(1, std::memory_order_acq_rel);
    if (completed) {
        admission.completed.fetch_add(1, std::memory_order_relaxed);
    }
}

void maybe_delete_work_record(WorkRecord* record) {
    if (!record || !record->closing || !record->work_finished ||
        record->deadline_timer_initialized || record->deadline_timer_closing) {
        return;
    }
    delete record;
}

std::atomic<uint32_t>& uv_failure_point() {
    static std::atomic<uint32_t> point{VJ_TASK_UV_FAILURE_NONE};
    return point;
}

std::atomic<VjTaskUvWakeupLeaseHook>& uv_wakeup_lease_hook() {
    static std::atomic<VjTaskUvWakeupLeaseHook> hook{nullptr};
    return hook;
}

std::atomic<void*>& uv_wakeup_lease_hook_data() {
    static std::atomic<void*> user_data{nullptr};
    return user_data;
}

bool consume_uv_failure(VjTaskUvFailurePoint point) {
    uint32_t expected = static_cast<uint32_t>(point);
    return uv_failure_point().compare_exchange_strong(
        expected, static_cast<uint32_t>(VJ_TASK_UV_FAILURE_NONE),
        std::memory_order_acq_rel, std::memory_order_acquire);
}

enum class UvRealmPhase : uint8_t {
    Open,
    Closing,
    Closed,
};

struct UvRealm {
    explicit UvRealm(VjVM* vm)
        : owner_vm(vm), owner_thread(std::this_thread::get_id()) {}

    VjVM* owner_vm = nullptr;
    std::thread::id owner_thread;
    std::mutex mutex;
    UvRealmPhase phase = UvRealmPhase::Open;
    uv_loop_t loop{};
    bool loop_ready = false;
    uv_async_t wakeup{};
    bool wakeup_ready = false;
    uv_async_t db_completion{};
    bool db_completion_ready = false;
    uv_poll_t shutdown_wakeup_poll{};
    bool shutdown_wakeup_poll_ready = false;
    std::atomic<bool> wakeup_pending{false};
    std::unordered_set<uv_handle_t*> live_handles;
    std::unordered_set<uv_handle_t*> closing_handles;
    std::unordered_set<uv_req_t*> live_requests;
    std::unordered_map<VjFuture*, TimerRecord*> timer_by_future;
    std::unordered_map<VjFuture*, WorkRecord*> work_by_future;
    std::deque<WorkRecord*> db_completed;
    std::atomic<size_t> db_pending{0};
    std::unordered_map<VjFuture*, TcpLoopbackRecord*> tcp_by_future;
    std::unordered_map<VjFuture*, UdpLoopbackRecord*> udp_by_future;
    std::unordered_set<CallbackTimerRecord*> callback_timers;
    std::unordered_set<ImmediateRecord*> immediates;
    std::unordered_map<void*, VjTaskUvRealmResourceShutdownFn> resources;
};

// Database work must not consume libuv's process-wide four-thread pool.  This
// executor is deliberately bounded and owns only native DB callbacks; all
// Promise/VM publication remains on the owning realm through db_completion.
class DbExecutor {
public:
    static DbExecutor& instance() {
        static auto* const executor = new DbExecutor();
        return *executor;
    }

    bool submit(WorkRecord* record) {
        if (!record) return false;
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopping_ || queue_.size() >= capacity_) return false;
        ensure_workers_locked();
        queue_.push_back(record);
        condition_.notify_one();
        return true;
    }

    void drain() {
        std::unique_lock<std::mutex> lock(mutex_);
        drained_.wait(lock, [this] { return queue_.empty() && active_ == 0; });
    }

private:
    DbExecutor() = default;

    void ensure_workers_locked() {
        if (!workers_.empty()) return;
        constexpr size_t kWorkerCount = 8;
        workers_.reserve(kWorkerCount);
        for (size_t index = 0; index < kWorkerCount; ++index) {
            workers_.emplace_back([this] { worker_loop(); });
        }
    }

    void worker_loop() {
        for (;;) {
            WorkRecord* record = nullptr;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                condition_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
                if (stopping_ && queue_.empty()) return;
                record = queue_.front();
                queue_.pop_front();
                ++active_;
            }
            if (record && record->work) record->work(record->user_data);
            if (record && record->realm) {
                UvRealm* realm = record->realm;
                size_t completed_count = 0;
                {
                    std::lock_guard<std::mutex> lock(realm->mutex);
                    realm->db_completed.push_back(record);
                    completed_count = realm->db_completed.size();
                }
                if (realm->db_completion_ready) {
                    const int wake_status = uv_async_send(&realm->db_completion);
                    if (::vj::runtime::runtime_diagnostic_config().native_async_trace_set) {
                        std::fprintf(stderr,
                                     "[VJ_NATIVE_ASYNC] db.worker-publish record=%p realm=%p pending=%zu wake=%d\n",
                                     static_cast<void*>(record), static_cast<void*>(realm),
                                     completed_count, wake_status);
                    }
                }
            }
            {
                std::lock_guard<std::mutex> lock(mutex_);
                --active_;
                if (queue_.empty() && active_ == 0) drained_.notify_all();
            }
        }
    }

    std::mutex mutex_;
    std::condition_variable condition_;
    std::condition_variable drained_;
    std::deque<WorkRecord*> queue_;
    std::vector<std::thread> workers_;
    size_t active_ = 0;
    static constexpr size_t capacity_ = 4096;
    bool stopping_ = false;
};

static std::mutex& uv_realms_mutex() {
    // The native runtime cleanup callback is registered with atexit and may
    // run after other function-static objects have started destruction. Keep
    // the registry mutex alive for the whole process so late teardown never
    // locks a destructed pthread mutex.
    static std::mutex* const mutex = new std::mutex();
    return *mutex;
}

using UvRealmRef = std::shared_ptr<UvRealm>;

static std::unordered_map<VjVM*, UvRealmRef>& uv_realms() {
    // This registry has the same process-lifetime contract as its mutex. The
    // owner cleanup path empties it explicitly; the container itself must not
    // be destroyed before a later atexit callback can inspect it.
    static auto* const realms = new std::unordered_map<VjVM*, UvRealmRef>();
    return *realms;
}

static UvRealm*& active_uv_realm() {
    static thread_local UvRealm* realm = nullptr;
    return realm;
}

class UvRealmScope {
public:
    explicit UvRealmScope(UvRealm* realm) : previous_(active_uv_realm()) {
        active_uv_realm() = realm;
    }
    ~UvRealmScope() {
        active_uv_realm() = previous_;
    }
    UvRealmScope(const UvRealmScope&) = delete;
    UvRealmScope& operator=(const UvRealmScope&) = delete;

private:
    UvRealm* previous_ = nullptr;
};

UvRealmRef find_realm(VjVM* owner_vm) {
    std::lock_guard<std::mutex> const lock(uv_realms_mutex());
    auto const it = uv_realms().find(owner_vm);
    return it == uv_realms().end() ? nullptr : it->second;
}

UvRealmRef ensure_realm(VjVM* owner_vm) {
    if (owner_vm && !vj::vm::vj_vm_native_is_owner_thread_impl(owner_vm)) return nullptr;
    std::lock_guard<std::mutex> const lock(uv_realms_mutex());
    auto [it, inserted] = uv_realms().try_emplace(owner_vm, nullptr);
    if (inserted) it->second = std::make_shared<UvRealm>(owner_vm);
    return it->second;
}

bool realm_is_owner_thread(const UvRealm* realm) {
    return realm && realm->owner_thread == std::this_thread::get_id();
}

UvRealmRef active_or_current_realm(bool create, bool require_owner = true) {
    if (active_uv_realm()) {
        UvRealmRef const realm = find_realm(active_uv_realm()->owner_vm);
        if (!realm || realm.get() != active_uv_realm()) return nullptr;
        return !require_owner || realm_is_owner_thread(realm.get()) ? realm : nullptr;
    }
    VjVM* const owner_vm = vj_vm_current();
    UvRealmRef const realm = create ? ensure_realm(owner_vm) : find_realm(owner_vm);
    return !require_owner || realm_is_owner_thread(realm.get()) ? realm : nullptr;
}

void erase_realm(VjVM* owner_vm, UvRealm* realm) {
    std::lock_guard<std::mutex> const lock(uv_realms_mutex());
    auto const it = uv_realms().find(owner_vm);
    if (it != uv_realms().end() && it->second.get() == realm) {
        uv_realms().erase(it);
    }
}

#define g_uv_mutex (active_uv_realm()->mutex)
#define g_loop (active_uv_realm()->loop)
#define g_loop_ready (active_uv_realm()->loop_ready)
#define g_wakeup (active_uv_realm()->wakeup)
#define g_wakeup_ready (active_uv_realm()->wakeup_ready)
#define g_wakeup_pending (active_uv_realm()->wakeup_pending)
#define g_timer_by_future (active_uv_realm()->timer_by_future)
#define g_work_by_future (active_uv_realm()->work_by_future)
#define g_tcp_by_future (active_uv_realm()->tcp_by_future)
#define g_udp_by_future (active_uv_realm()->udp_by_future)
#define g_callback_timers (active_uv_realm()->callback_timers)
#define g_immediates (active_uv_realm()->immediates)

bool register_handle(UvRealm* realm, uv_handle_t* handle) {
    if (!realm || !handle || !realm->live_handles.insert(handle).second) return false;
    uv_ledger_totals().handles_registered.fetch_add(1, std::memory_order_relaxed);
    return true;
}

void unregister_handle(UvRealm* realm, uv_handle_t* handle) {
    if (!realm || !handle || realm->live_handles.erase(handle) == 0) return;
    uv_ledger_totals().handles_registered.fetch_sub(1, std::memory_order_relaxed);
}

bool close_handle_once(UvRealm* realm, uv_handle_t* handle, uv_close_cb close_callback) {
    if (!realm || !handle || !realm->live_handles.contains(handle)) return false;
    if (!realm->closing_handles.insert(handle).second) {
        uv_ledger_totals().duplicate_close_requests.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    uv_close(handle, close_callback);
    return true;
}

void complete_handle_close(UvRealm* realm, uv_handle_t* handle) {
    if (!realm || !handle) return;
    if (realm->closing_handles.erase(handle) == 0) return;
    if (realm->live_handles.erase(handle) == 0) return;
    uv_ledger_totals().handles_closed.fetch_add(1, std::memory_order_relaxed);
}

bool register_request(UvRealm* realm, uv_req_t* request) {
    if (!realm || !request || !realm->live_requests.insert(request).second) return false;
    uv_ledger_totals().requests_registered.fetch_add(1, std::memory_order_relaxed);
    return true;
}

void complete_request(UvRealm* realm, uv_req_t* request) {
    if (!realm || !request || realm->live_requests.erase(request) == 0) return;
    uv_ledger_totals().requests_completed.fetch_add(1, std::memory_order_relaxed);
}

void on_db_completion(uv_async_t* handle) {
    auto* const realm = handle ? static_cast<UvRealm*>(handle->data) : nullptr;
    if (!realm) return;
    if (::vj::runtime::runtime_diagnostic_config().native_async_trace_set) {
        size_t completed_count = 0;
        {
            std::lock_guard<std::mutex> const lock(realm->mutex);
            completed_count = realm->db_completed.size();
        }
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] db.owner-callback realm=%p pending=%zu\n",
                     static_cast<void*>(realm), completed_count);
    }
    UvRealmScope const realm_scope(realm);
    for (;;) {
        WorkRecord* record = nullptr;
        {
            std::lock_guard<std::mutex> const lock(realm->mutex);
            if (realm->db_completed.empty()) break;
            record = realm->db_completed.front();
            realm->db_completed.pop_front();
        }
        complete_work_on_owner(record, nullptr, 0);
        realm->db_pending.fetch_sub(1, std::memory_order_acq_rel);
    }
    // Keep the realm alive only while DB completions are outstanding. The
    // handle is initially unreferenced so an idle VM can exit normally.
    if (realm->db_pending.load(std::memory_order_acquire) == 0) {
        uv_unref(reinterpret_cast<uv_handle_t*>(&realm->db_completion));
    }
}

void on_wakeup_closed(uv_handle_t* handle) {
    auto* realm = static_cast<UvRealm*>(handle->data);
    complete_handle_close(realm, handle);
}

void on_shutdown_wakeup_poll(uv_poll_t*, int, int) {
    // The signal handler owns the shutdown flag.  This poll handle only makes
    // that async-signal-safe pipe observable to a blocking libuv owner loop.
}

void on_shutdown_wakeup_poll_closed(uv_handle_t* handle) {
    auto* realm = static_cast<UvRealm*>(handle->data);
    complete_handle_close(realm, handle);
}

bool ensure_loop_locked(void) {
    if (active_uv_realm()->phase != UvRealmPhase::Open) return false;
    if (g_loop_ready) return true;

    if (uv_loop_init(&g_loop) != 0) return false;
    if (uv_async_init(&g_loop, &g_wakeup, [](uv_async_t* handle) {
            auto* realm = static_cast<UvRealm*>(handle->data);
            if (realm) realm->wakeup_pending.store(false, std::memory_order_release);
        }) != 0) {
        (void)uv_loop_close(&g_loop);
        return false;
    }
    // This is runtime-internal wakeup plumbing, not user-visible work. It
    // must wake an active loop without keeping an otherwise idle loop alive;
    // Node applies the same liveness separation to internal handles.
    uv_unref(reinterpret_cast<uv_handle_t*>(&g_wakeup));
    g_wakeup.data = active_uv_realm();
    (void)register_handle(active_uv_realm(),
                          reinterpret_cast<uv_handle_t*>(&g_wakeup));
    g_wakeup_ready = true;
    if (uv_async_init(&g_loop, &active_uv_realm()->db_completion, on_db_completion) != 0) {
        (void)close_handle_once(active_uv_realm(),
                                reinterpret_cast<uv_handle_t*>(&g_wakeup),
                                on_wakeup_closed);
        g_wakeup_ready = false;
        (void)uv_run(&g_loop, UV_RUN_NOWAIT);
        (void)uv_loop_close(&g_loop);
        return false;
    }
    active_uv_realm()->db_completion.data = active_uv_realm();
    uv_unref(reinterpret_cast<uv_handle_t*>(&active_uv_realm()->db_completion));
    if (!register_handle(active_uv_realm(),
                         reinterpret_cast<uv_handle_t*>(&active_uv_realm()->db_completion))) {
        (void)uv_close(reinterpret_cast<uv_handle_t*>(&active_uv_realm()->db_completion), nullptr);
        (void)close_handle_once(active_uv_realm(),
                                reinterpret_cast<uv_handle_t*>(&g_wakeup),
                                on_wakeup_closed);
        g_wakeup_ready = false;
        (void)uv_run(&g_loop, UV_RUN_NOWAIT);
        (void)uv_loop_close(&g_loop);
        return false;
    }
    active_uv_realm()->db_completion_ready = true;
#ifndef _WIN32
    int const shutdown_fd = vj::runtime::process_shutdown_control().wakeup_fd();
    if (shutdown_fd >= 0) {
        if (uv_poll_init(&g_loop, &active_uv_realm()->shutdown_wakeup_poll,
                         shutdown_fd) != 0) {
            (void)close_handle_once(active_uv_realm(),
                                    reinterpret_cast<uv_handle_t*>(&g_wakeup),
                                    on_wakeup_closed);
            g_wakeup_ready = false;
            (void)uv_run(&g_loop, UV_RUN_NOWAIT);
            (void)uv_loop_close(&g_loop);
            return false;
        }
        auto* const poll_handle = &active_uv_realm()->shutdown_wakeup_poll;
        poll_handle->data = active_uv_realm();
        if (!register_handle(active_uv_realm(),
                             reinterpret_cast<uv_handle_t*>(poll_handle)) ||
            uv_poll_start(poll_handle, UV_READABLE, on_shutdown_wakeup_poll) != 0) {
            if (active_uv_realm()->live_handles.contains(
                    reinterpret_cast<uv_handle_t*>(poll_handle))) {
                (void)close_handle_once(active_uv_realm(),
                                        reinterpret_cast<uv_handle_t*>(poll_handle),
                                        on_shutdown_wakeup_poll_closed);
            }
            (void)close_handle_once(active_uv_realm(),
                                    reinterpret_cast<uv_handle_t*>(&g_wakeup),
                                    on_wakeup_closed);
            g_wakeup_ready = false;
            (void)uv_run(&g_loop, UV_RUN_NOWAIT);
            (void)uv_loop_close(&g_loop);
            return false;
        }
        // This is an internal shutdown wakeup, not user-visible liveness.
        // Keep it from making an otherwise idle task realm appear alive; an
        // active listener or task handle still drives the loop to the poll.
        uv_unref(reinterpret_cast<uv_handle_t*>(poll_handle));
        active_uv_realm()->shutdown_wakeup_poll_ready = true;
    }
#endif
    g_loop_ready = true;
    return true;
}

bool realm_access_register_handle(void* token, uv_handle_s* handle) {
    auto* const realm = static_cast<UvRealm*>(token);
    return realm && realm == active_uv_realm() &&
           register_handle(realm, reinterpret_cast<uv_handle_t*>(handle));
}

bool realm_access_close_handle(void* token, uv_handle_s* handle,
                               VjTaskUvRealmHandleCloseFn close_fn) {
    auto* const realm = static_cast<UvRealm*>(token);
    return realm && realm == active_uv_realm() && close_fn &&
           close_handle_once(realm, reinterpret_cast<uv_handle_t*>(handle), close_fn);
}

bool realm_access_register_request(void* token, uv_req_s* request) {
    auto* const realm = static_cast<UvRealm*>(token);
    return realm && realm == active_uv_realm() &&
           register_request(realm, reinterpret_cast<uv_req_t*>(request));
}

enum class UvRealmVisitMode : uint8_t {
    Open,
    Closing,
    Callback,
};

bool visit_owner_realm(UvRealmVisitMode mode, VjTaskUvRealmVisitFn visit,
                       void* user_data) {
    if (!visit) return false;
    UvRealmRef const realm = active_or_current_realm(mode == UvRealmVisitMode::Open);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (mode == UvRealmVisitMode::Open) {
        if (realm->phase != UvRealmPhase::Open || !ensure_loop_locked()) return false;
    } else if (mode == UvRealmVisitMode::Closing) {
        if (realm->phase != UvRealmPhase::Closing || !g_loop_ready) return false;
    } else if (realm->phase == UvRealmPhase::Closed || !g_loop_ready) {
        return false;
    }
    VjTaskUvRealmAccess const access{
        reinterpret_cast<uv_loop_s*>(&g_loop),
        realm.get(),
        realm_access_register_handle,
        realm_access_close_handle,
        realm_access_register_request,
    };
    return visit(&access, user_data);
}

bool future_busy_locked(VjFuture* future) {
    return g_timer_by_future.contains(future) || g_work_by_future.contains(future) ||
           g_tcp_by_future.contains(future) || g_udp_by_future.contains(future);
}

void complete_promise(PromiseSettlement settlement) {
    if (!settlement.promise) return;
    vj::vm::VmExecutionScope execution_scope(
        settlement.owner_vm,
        vj::vm::VmExecutionContextPolicy::PreserveWhenEmpty);
    if (settlement.owner_vm && !execution_scope) {
        std::fprintf(stderr,
                     "VJ task completion reached a non-owner VM thread\n");
        (void)vj_promise_reject(settlement.promise, nullptr);
        vj_promise_destroy(settlement.promise);
        return;
    }
    (void)vj_promise_resolve(settlement.promise, settlement.value_bits);
    vj_promise_destroy(settlement.promise);
    // Publish completion only. The product owner performs the microtask and
    // continuation checkpoint after the transport callback returns. Re-entering
    // the owner pump here makes every libuv completion synchronously execute a
    // VJ continuation on the libuv callback stack, serializing otherwise
    // independent I/O and coupling the shared bridge to one host's scheduler.
    // This is the same publication/checkpoint split used by V8: settling a
    // Promise queues work; the isolate checkpoint consumes it at the owner
    // boundary.
}

void on_timer_closed(uv_handle_t* handle) {
    auto* record = static_cast<TimerRecord*>(handle->data);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    complete_handle_close(record->realm, handle);
    if (record->promise) {
        vj_promise_destroy(record->promise);
        record->promise = nullptr;
    }
    delete record;
}

PromiseSettlement finish_timer_locked(TimerRecord* record, bool resolve) {
    if (!record || record->closing) return {};
    PromiseSettlement settlement;
    record->armed = false;
    record->closing = true;
    if (record->future) {
        g_timer_by_future.erase(record->future);
        record->future = nullptr;
    }
    if (resolve && record->promise) {
        settlement = {record->promise, record->value_bits, record->owner_vm};
        record->promise = nullptr;
    }
    (void)close_handle_once(record->realm,
                            reinterpret_cast<uv_handle_t*>(&record->handle),
                            on_timer_closed);
    return settlement;
}

void on_timer(uv_timer_t* handle) {
    auto* record = static_cast<TimerRecord*>(handle->data);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    PromiseSettlement settlement;
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        if (!record->armed || record->closing) return;
        settlement = finish_timer_locked(record, true);
    }
    complete_promise(settlement);
}

void on_work_deadline_closed(uv_handle_t* handle) {
    auto* record = static_cast<WorkRecord*>(handle->data);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    complete_handle_close(record->realm, handle);
    record->deadline_timer_initialized = false;
    record->deadline_timer_closing = false;
    maybe_delete_work_record(record);
}

void close_work_deadline_timer_locked(WorkRecord* record) {
    if (!record || !record->deadline_timer_initialized ||
        record->deadline_timer_closing) {
        return;
    }
    (void)uv_timer_stop(&record->deadline_timer);
    record->deadline_timer_closing = close_handle_once(
        record->realm, reinterpret_cast<uv_handle_t*>(&record->deadline_timer),
        on_work_deadline_closed);
    if (!record->deadline_timer_closing) {
        record->deadline_timer_initialized = false;
    }
}

void on_work_deadline(uv_timer_t* handle) {
    auto* record = static_cast<WorkRecord*>(handle->data);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    VjFuture* future = nullptr;
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        if (record->closing || record->deadline_expired || !record->future) return;
        record->deadline_expired = true;
        record->cancelled = true;
        future = record->future;
        uv_work_admission().deadline_expired.fetch_add(1, std::memory_order_relaxed);
        close_work_deadline_timer_locked(record);
    }
    // Cancellation is published only after the owner-side bridge state has
    // been marked. The worker may still be running; uv_cancel cannot interrupt
    // arbitrary native code, so on_pool_after remains responsible for the
    // final slot release and user-data destruction.
    (void)vj_future_cancel(future);
}

void on_callback_timer_closed(uv_handle_t* handle) {
    auto* record = static_cast<CallbackTimerRecord*>(handle->data);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    complete_handle_close(record->realm, handle);
    g_callback_timers.erase(record);
    delete record;
}

void on_callback_timer(uv_timer_t* handle) {
    auto* record = static_cast<CallbackTimerRecord*>(handle->data);
    if (!record || record->closing) return;
    UvRealmScope const realm_scope(record->realm);
    VjTaskUvCallbackFn fn = record->fn;
    void* user_data = record->user_data;
    record->fn = nullptr;
    record->user_data = nullptr;
    record->closing = true;
    if (fn) fn(user_data);
    // Node: after each macrotask callback, drain nextTick + microtasks before
    // the next timer/check callback in the same libuv iteration.
    (void)vj_event_loop_drain_once();
    (void)close_handle_once(record->realm,
                            reinterpret_cast<uv_handle_t*>(&record->handle),
                            on_callback_timer_closed);
}

void on_bounded_run_timer(uv_timer_t*) {}

void on_bounded_run_timer_closed(uv_handle_t* handle) {
    auto* record = static_cast<BoundedRunTimerRecord*>(handle->data);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    complete_handle_close(record->realm, handle);
    record->closed = true;
}

void on_immediate_closed(uv_handle_t* handle) {
    auto* record = static_cast<ImmediateRecord*>(handle->data);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    complete_handle_close(record->realm, handle);
    record->pending_closes -= 1;
    if (record->pending_closes > 0) return;
    g_immediates.erase(record);
    delete record;
}

void close_immediate_handles(ImmediateRecord* record) {
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    record->check.data = record;
    record->idle.data = record;
    if (close_handle_once(record->realm,
                          reinterpret_cast<uv_handle_t*>(&record->check),
                          on_immediate_closed)) {
        record->pending_closes += 1;
    }
    if (close_handle_once(record->realm,
                          reinterpret_cast<uv_handle_t*>(&record->idle),
                          on_immediate_closed)) {
        record->pending_closes += 1;
    }
    if (record->pending_closes == 0) {
        g_immediates.erase(record);
        delete record;
    }
}

void finish_immediate(ImmediateRecord* record) {
    if (!record || record->closing) return;
    UvRealmScope const realm_scope(record->realm);
    record->closing = true;
    VjTaskUvCallbackFn fn = record->fn;
    void* user_data = record->user_data;
    record->fn = nullptr;
    record->user_data = nullptr;
    (void)uv_check_stop(&record->check);
    (void)uv_idle_stop(&record->idle);
    if (fn) fn(user_data);
    (void)vj_event_loop_drain_once();
    close_immediate_handles(record);
}

void on_immediate_check(uv_check_t* handle) {
    auto* record = static_cast<ImmediateRecord*>(handle->data);
    if (!record) return;
    finish_immediate(record);
}

void on_immediate_idle(uv_idle_t* handle) {
    // Keep the loop alive so the check phase runs in the same turn.
    (void)handle;
}

PromiseSettlement finish_work_locked(WorkRecord* record, bool resolve) {
    if (!record || record->closing) return {};
    PromiseSettlement settlement;
    record->closing = true;
    if (record->future) {
        g_work_by_future.erase(record->future);
        record->future = nullptr;
    }
    if (resolve && record->promise && !record->cancelled) {
        settlement = {record->promise, record->value_bits, record->owner_vm};
        record->promise = nullptr;
    }
    if (record->promise) {
        vj_promise_destroy(record->promise);
        record->promise = nullptr;
    }
    release_uv_work_slot(record, true);
    record->work_finished = true;
    delete record;
    return settlement;
}

void on_pool_work(uv_work_t* req) {
    auto* const record = req ? static_cast<WorkRecord*>(req->data) : nullptr;
    if (!record || !record->work) return;
    // This callback is deliberately a native-only boundary. It must never
    // enter a VM, touch VJ values, or publish a future. The owner callback is
    // the only place where those operations are allowed.
    record->work(record->user_data);
}

void reject_promise(VjPromise* promise, VjVM* owner_vm) {
    if (!promise) return;
    vj::vm::VmExecutionScope execution_scope(
        owner_vm, vj::vm::VmExecutionContextPolicy::PreserveWhenEmpty);
    if (owner_vm && !execution_scope) {
        std::fprintf(stderr,
                     "VJ task rejection reached a non-owner VM thread\n");
        (void)vj_promise_reject(promise, nullptr);
        vj_promise_destroy(promise);
        return;
    }
    (void)vj_promise_reject(promise, nullptr);
    vj_promise_destroy(promise);
    // Rejection publishes completion only. The owning product boundary runs
    // the nextTick/microtask checkpoint after this libuv callback returns,
    // matching the successful settlement path and avoiding reentrant VJ
    // execution on the worker-completion stack.
}

// Owner-side completion protocol shared by libuv work and the native runtime
// executors.  The worker transport only supplies the record, request token,
// and status; Promise settlement and resource destruction stay here so a
// future executor cannot accidentally publish VM state from a worker thread.
void complete_work_on_owner(WorkRecord* record, uv_req_t* request, int status) {
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);

    // The legacy pool-result probe uses the compact settlement path below.
    // Real native work has an explicit owner publication callback so the
    // worker can return opaque native state without publishing VM-visible
    // handles from a foreign thread.
    if (record->after) {
        VjPromise* promise = nullptr;
        VjVM* owner_vm = nullptr;
        VjTaskUvWorkAfterFn after = nullptr;
        VjTaskUvWorkDestroyFn destroy = nullptr;
        void* user_data = nullptr;
        bool cancelled = false;
        {
            std::lock_guard<std::mutex> const lock(g_uv_mutex);
            complete_request(record->realm, request);
            if (record->future) {
                g_work_by_future.erase(record->future);
                record->future = nullptr;
            }
            record->closing = true;
            record->work_finished = true;
            close_work_deadline_timer_locked(record);
            promise = record->promise;
            record->promise = nullptr;
            owner_vm = record->owner_vm;
            after = record->after;
            destroy = record->destroy;
            user_data = record->user_data;
            cancelled = record->cancelled;
            release_uv_work_slot(record, true);
            maybe_delete_work_record(record);
        }

        bool success = status == 0 && !cancelled;
        uint64_t value_bits = 0;
        const auto owner_callback_started = std::chrono::steady_clock::now();
        const auto after_started = std::chrono::steady_clock::now();
        {
            vj::vm::VmExecutionScope execution_scope(
                owner_vm,
                vj::vm::VmExecutionContextPolicy::PreserveWhenEmpty);
            if (owner_vm && !execution_scope) {
                std::fprintf(stderr,
                             "VJ task completion callback reached a non-owner VM thread\n");
                success = false;
            } else if (success) {
                success = after(user_data, status, &value_bits);
            }
        }
        const double after_ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - after_started).count();

        const auto publish_started = std::chrono::steady_clock::now();
        if (success) {
            complete_promise({promise, value_bits, owner_vm});
        } else if (cancelled) {
            // The consumer has already transitioned the future to cancelled,
            // or detached it. Drop only the bridge's promise reference.
            vj_promise_destroy(promise);
        } else {
            reject_promise(promise, owner_vm);
        }
        if (::vj::runtime::runtime_diagnostic_config().http_profile_set) {
            const double publish_ms = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - publish_started).count();
            const double total_ms = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - owner_callback_started).count();
            std::fprintf(stderr,
                         "[VJ_HTTP_PROFILE] db_completion after_ms=%.3f "
                         "promise_publish_ms=%.3f owner_callback_ms=%.3f\n",
                         after_ms, publish_ms, total_ms);
        }
        if (destroy) destroy(user_data);
        return;
    }

    PromiseSettlement settlement;
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        complete_request(record->realm, request);
        settlement = finish_work_locked(record, status == 0 && !record->cancelled);
    }
    complete_promise(settlement);
}

void on_pool_after(uv_work_t* req, int status) {
    if (!req) return;
    complete_work_on_owner(static_cast<WorkRecord*>(req->data),
                           reinterpret_cast<uv_req_t*>(req), status);
}

void tcp_maybe_delete(TcpLoopbackRecord* record) {
    if (!record || !record->settled || record->pending_closes > 0 ||
        record->pending_requests > 0) return;
    if (record->promise) {
        vj_promise_destroy(record->promise);
        record->promise = nullptr;
    }
    delete record;
}

void tcp_on_handle_closed(uv_handle_t* handle) {
    auto* record = static_cast<TcpLoopbackRecord*>(handle->data);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    complete_handle_close(record->realm, handle);
    record->pending_closes -= 1;
    tcp_maybe_delete(record);
}

void tcp_close_handle(uv_handle_t* handle, TcpLoopbackRecord* record) {
    if (!handle || !record) return;
    handle->data = record;
    if (close_handle_once(record->realm, handle, tcp_on_handle_closed)) {
        record->pending_closes += 1;
    }
}

PromiseSettlement tcp_settle_locked(TcpLoopbackRecord* record, bool resolve) {
    if (!record || record->settled) return {};
    PromiseSettlement settlement;
    UvRealmScope const realm_scope(record->realm);
    record->settled = true;
    if (record->future) {
        g_tcp_by_future.erase(record->future);
        record->future = nullptr;
    }
    if (resolve && !record->cancelled && record->promise) {
        settlement = {record->promise, record->value_bits, record->owner_vm};
        record->promise = nullptr;
    }
    tcp_close_handle(reinterpret_cast<uv_handle_t*>(&record->server), record);
    tcp_close_handle(reinterpret_cast<uv_handle_t*>(&record->client), record);
    if (record->peer_live) {
        tcp_close_handle(reinterpret_cast<uv_handle_t*>(&record->peer), record);
    }
    tcp_maybe_delete(record);
    return settlement;
}

void on_tcp_connection(uv_stream_t* server, int status) {
    auto* record = static_cast<TcpLoopbackRecord*>(server->data);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        if (record->settled || record->cancelled) return;
        if (status < 0) {
            (void)tcp_settle_locked(record, false);
            return;
        }
        if (uv_tcp_init(&g_loop, &record->peer) != 0) {
            (void)tcp_settle_locked(record, false);
            return;
        }
        record->peer.data = record;
        (void)register_handle(record->realm,
                              reinterpret_cast<uv_handle_t*>(&record->peer));
        record->peer_live = true;
        if (uv_accept(server, reinterpret_cast<uv_stream_t*>(&record->peer)) != 0) {
            (void)tcp_settle_locked(record, false);
        }
    }
}

void on_tcp_connect(uv_connect_t* req, int status) {
    auto* record = static_cast<TcpLoopbackRecord*>(req->data);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    PromiseSettlement settlement;
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        complete_request(record->realm, reinterpret_cast<uv_req_t*>(req));
        record->pending_requests -= 1;
        if (!record->settled) {
            settlement = tcp_settle_locked(record, status == 0 && !record->cancelled);
        } else {
            tcp_maybe_delete(record);
        }
    }
    complete_promise(settlement);
}

void udp_maybe_delete(UdpLoopbackRecord* record) {
    if (!record || !record->settled || record->pending_closes > 0 ||
        record->pending_requests > 0) return;
    if (record->promise) {
        vj_promise_destroy(record->promise);
        record->promise = nullptr;
    }
    delete record;
}

void udp_on_handle_closed(uv_handle_t* handle) {
    auto* record = static_cast<UdpLoopbackRecord*>(handle->data);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    complete_handle_close(record->realm, handle);
    record->pending_closes -= 1;
    udp_maybe_delete(record);
}

void udp_close_handle(uv_handle_t* handle, UdpLoopbackRecord* record) {
    if (!handle || !record) return;
    handle->data = record;
    if (close_handle_once(record->realm, handle, udp_on_handle_closed)) {
        record->pending_closes += 1;
    }
}

PromiseSettlement udp_settle_locked(UdpLoopbackRecord* record, bool resolve) {
    if (!record || record->settled) return {};
    PromiseSettlement settlement;
    UvRealmScope const realm_scope(record->realm);
    record->settled = true;
    if (record->future) {
        g_udp_by_future.erase(record->future);
        record->future = nullptr;
    }
    if (resolve && !record->cancelled && record->promise) {
        settlement = {record->promise, record->value_bits, record->owner_vm};
        record->promise = nullptr;
    }
    (void)uv_udp_recv_stop(&record->server);
    udp_close_handle(reinterpret_cast<uv_handle_t*>(&record->server), record);
    udp_close_handle(reinterpret_cast<uv_handle_t*>(&record->client), record);
    udp_maybe_delete(record);
    return settlement;
}

void on_udp_alloc(uv_handle_t* /*handle*/, size_t suggested_size, uv_buf_t* buf) { // NOLINT(misc-include-cleaner): libuv callback type.
    buf->base = static_cast<char*>(malloc(suggested_size));
    buf->len = buf->base ? suggested_size : 0;
}

void on_udp_recv(uv_udp_t* handle, ssize_t nread, const uv_buf_t* buf, // NOLINT(misc-include-cleaner): libuv/POSIX callback types.
                 const struct sockaddr* /*addr*/, unsigned /*flags*/) {
    auto* record = static_cast<UdpLoopbackRecord*>(handle->data);
    if (buf && buf->base) free(buf->base);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    PromiseSettlement settlement;
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        if (record->settled) return;
        settlement = udp_settle_locked(record, nread > 0 && !record->cancelled);
    }
    complete_promise(settlement);
}

void on_udp_send(uv_udp_send_t* req, int status) {
    auto* record = static_cast<UdpLoopbackRecord*>(req->data);
    if (!record) return;
    UvRealmScope const realm_scope(record->realm);
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    complete_request(record->realm, reinterpret_cast<uv_req_t*>(req));
    record->pending_requests -= 1;
    if (status < 0 && !record->settled) {
        (void)udp_settle_locked(record, false);
    } else if (record->settled) {
        udp_maybe_delete(record);
    }
}

#endif

}  // namespace

bool vj_task_uv_available_impl(void) {
#ifdef VJ_HAS_LIBUV
    return true;
#else
    return false;
#endif
}

bool vj_task_uv_start_timer_impl(int64_t delay_ms, VjPromise* promise, uint64_t value_bits) {
#ifndef VJ_HAS_LIBUV
    (void)delay_ms;
    (void)promise;
    (void)value_bits;
    return false;
#else
    if (!promise || !promise->future || delay_ms < 0) return false;
    UvRealmRef const realm = active_or_current_realm(true);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (!ensure_loop_locked()) return false;
    if (future_busy_locked(promise->future)) return false;

    auto* record = new (std::nothrow) TimerRecord();
    if (!record) return false;
    record->promise = promise;
    record->future = promise->future;
    record->value_bits = value_bits;
    record->armed = true;
    record->owner_vm = vj_vm_current();
    record->realm = realm.get();
    record->handle.data = record;

    if (uv_timer_init(&g_loop, &record->handle) != 0) {
        record->promise = nullptr;
        delete record;
        return false;
    }
    (void)register_handle(realm.get(), reinterpret_cast<uv_handle_t*>(&record->handle));
    if (uv_timer_start(&record->handle, on_timer, static_cast<uint64_t>(delay_ms), 0) != 0) {
        record->promise = nullptr;
        record->future = nullptr;
        record->closing = true;
        (void)close_handle_once(realm.get(),
                                reinterpret_cast<uv_handle_t*>(&record->handle),
                                on_timer_closed);
        return false;
    }
    g_timer_by_future.emplace(record->future, record);
    return true;
#endif
}

bool vj_task_uv_start_pool_result_impl(VjPromise* promise, uint64_t value_bits) {
#ifndef VJ_HAS_LIBUV
    (void)promise;
    (void)value_bits;
    return false;
#else
    if (!promise || !promise->future) return false;
    UvRealmRef const realm = active_or_current_realm(true);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (!ensure_loop_locked()) return false;
    if (future_busy_locked(promise->future)) return false;

    if (!reserve_uv_work_slot()) return false;

    auto* record = new (std::nothrow) WorkRecord();
    if (!record) {
        UvWorkAdmission& admission = uv_work_admission();
        admission.pending.fetch_sub(1, std::memory_order_acq_rel);
        return false;
    }
    record->work_slot_reserved = true;
    record->promise = promise;
    record->future = promise->future;
    record->value_bits = value_bits;
    record->owner_vm = vj_vm_current();
    record->realm = realm.get();
    record->req.data = record;

    if (uv_queue_work(&g_loop, &record->req, on_pool_work, on_pool_after) != 0) {
        record->promise = nullptr;
        release_uv_work_slot(record, false);
        delete record;
        return false;
    }
    uv_work_admission().submitted.fetch_add(1, std::memory_order_relaxed);
    (void)register_request(realm.get(), reinterpret_cast<uv_req_t*>(&record->req));
    g_work_by_future.emplace(record->future, record);
    return true;
#endif
}

bool vj_task_uv_start_work_impl(VjPromise* promise, VjTaskUvWorkFn work,
                                VjTaskUvWorkAfterFn after,
                                VjTaskUvWorkDestroyFn destroy, void* user_data) {
    return vj_task_uv_start_work_with_deadline_impl(
        promise, work, after, destroy, user_data, 0);
}

bool vj_task_uv_start_work_with_deadline_impl(
    VjPromise* promise, VjTaskUvWorkFn work, VjTaskUvWorkAfterFn after,
    VjTaskUvWorkDestroyFn destroy, void* user_data, int64_t timeout_ms) {
#ifndef VJ_HAS_LIBUV
    (void)promise;
    (void)work;
    (void)after;
    (void)destroy;
    (void)user_data;
    (void)timeout_ms;
    return false;
#else
    if (!promise || !promise->future || !work || !after || timeout_ms < 0) {
        return false;
    }
    UvRealmRef const realm = active_or_current_realm(true);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (!ensure_loop_locked()) return false;
    if (future_busy_locked(promise->future)) return false;

    if (!reserve_uv_work_slot()) return false;

    auto* const record = new (std::nothrow) WorkRecord();
    if (!record) {
        UvWorkAdmission& admission = uv_work_admission();
        admission.pending.fetch_sub(1, std::memory_order_acq_rel);
        return false;
    }
    record->work_slot_reserved = true;
    record->promise = promise;
    record->future = promise->future;
    record->work = work;
    record->after = after;
    record->destroy = destroy;
    record->user_data = user_data;
    record->owner_vm = vj_vm_current();
    record->realm = realm.get();
    record->req.data = record;

    if (timeout_ms > 0) {
        record->deadline_timer.data = record;
        if (uv_timer_init(&g_loop, &record->deadline_timer) != 0) {
            record->promise = nullptr;
            release_uv_work_slot(record, false);
            delete record;
            return false;
        }
        record->deadline_timer_initialized = true;
        (void)register_handle(
            realm.get(), reinterpret_cast<uv_handle_t*>(&record->deadline_timer));
        if (uv_timer_start(&record->deadline_timer, on_work_deadline,
                           static_cast<uint64_t>(timeout_ms), 0) != 0) {
            record->promise = nullptr;
            record->future = nullptr;
            record->closing = true;
            record->work_finished = true;
            release_uv_work_slot(record, false);
            close_work_deadline_timer_locked(record);
            maybe_delete_work_record(record);
            return false;
        }
    }

    if (uv_queue_work(&g_loop, &record->req, on_pool_work, on_pool_after) != 0) {
        record->promise = nullptr;
        record->future = nullptr;
        record->closing = true;
        record->work_finished = true;
        release_uv_work_slot(record, false);
        close_work_deadline_timer_locked(record);
        maybe_delete_work_record(record);
        return false;
    }
    uv_work_admission().submitted.fetch_add(1, std::memory_order_relaxed);
    (void)register_request(realm.get(), reinterpret_cast<uv_req_t*>(&record->req));
    g_work_by_future.emplace(record->future, record);
    return true;
#endif
}

bool vj_task_uv_start_db_work_impl(
    VjPromise* promise, VjTaskUvWorkFn work, VjTaskUvWorkAfterFn after,
    VjTaskUvWorkDestroyFn destroy, void* user_data) {
#ifndef VJ_HAS_LIBUV
    (void)promise; (void)work; (void)after; (void)destroy; (void)user_data;
    return false;
#else
    if (!promise || !promise->future || !work || !after) return false;
    UvRealmRef const realm = active_or_current_realm(true);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (!ensure_loop_locked() || future_busy_locked(promise->future) ||
        !reserve_uv_work_slot()) return false;

    auto* const record = new (std::nothrow) WorkRecord();
    if (!record) {
        uv_work_admission().pending.fetch_sub(1, std::memory_order_acq_rel);
        return false;
    }
    record->work_slot_reserved = true;
    record->dedicated_executor = true;
    record->promise = promise;
    record->future = promise->future;
    record->work = work;
    record->after = after;
    record->destroy = destroy;
    record->user_data = user_data;
    record->owner_vm = vj_vm_current();
    record->realm = realm.get();
    realm->db_pending.fetch_add(1, std::memory_order_acq_rel);
    uv_ref(reinterpret_cast<uv_handle_t*>(&realm->db_completion));
    if (!DbExecutor::instance().submit(record)) {
        realm->db_pending.fetch_sub(1, std::memory_order_acq_rel);
        uv_unref(reinterpret_cast<uv_handle_t*>(&realm->db_completion));
        record->promise = nullptr;
        release_uv_work_slot(record, false);
        delete record;
        return false;
    }
    // A referenced async handle is required while the only outstanding work
    // is in the dedicated executor; otherwise UV_RUN_ONCE can return before
    // the worker's owner-side completion is observable.
    uv_work_admission().submitted.fetch_add(1, std::memory_order_relaxed);
    g_work_by_future.emplace(record->future, record);
    return true;
#endif
}

bool vj_task_uv_start_tcp_loopback_impl(VjPromise* promise, uint64_t value_bits) {
#ifndef VJ_HAS_LIBUV
    (void)promise;
    (void)value_bits;
    return false;
#else
    if (!promise || !promise->future) return false;
    UvRealmRef const realm = active_or_current_realm(true);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (!ensure_loop_locked()) return false;
    if (future_busy_locked(promise->future)) return false;

    auto* record = new (std::nothrow) TcpLoopbackRecord();
    if (!record) return false;
    record->promise = promise;
    record->future = promise->future;
    record->value_bits = value_bits;
    record->owner_vm = vj_vm_current();
    record->realm = realm.get();
    record->server.data = record;
    record->client.data = record;
    record->connect_req.data = record;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // NOLINT(misc-include-cleaner): POSIX byte-order API.
    addr.sin_port = 0;

    if (uv_tcp_init(&g_loop, &record->server) != 0) {
        record->promise = nullptr;
        record->future = nullptr;
        delete record;
        return false;
    }
    (void)register_handle(realm.get(), reinterpret_cast<uv_handle_t*>(&record->server));
    if (consume_uv_failure(VJ_TASK_UV_FAILURE_TCP_CLIENT_INIT) ||
        uv_tcp_init(&g_loop, &record->client) != 0) {
        record->promise = nullptr;
        record->future = nullptr;
        (void)tcp_settle_locked(record, false);
        return false;
    }
    (void)register_handle(realm.get(), reinterpret_cast<uv_handle_t*>(&record->client));
    if (uv_tcp_bind(&record->server, reinterpret_cast<const sockaddr*>(&addr), 0) != 0 ||
        uv_listen(reinterpret_cast<uv_stream_t*>(&record->server), 1, on_tcp_connection) != 0) {
        record->promise = nullptr;
        record->future = nullptr;
        (void)tcp_settle_locked(record, false);
        return false;
    }

    sockaddr_storage bound{};
    int namelen = sizeof(bound);
    if (uv_tcp_getsockname(&record->server, reinterpret_cast<sockaddr*>(&bound), &namelen) != 0) {
        record->promise = nullptr;
        record->future = nullptr;
        (void)tcp_settle_locked(record, false);
        return false;
    }

    if (uv_tcp_connect(&record->connect_req, &record->client,
                       reinterpret_cast<const sockaddr*>(&bound), on_tcp_connect) != 0) {
        record->promise = nullptr;
        record->future = nullptr;
        (void)tcp_settle_locked(record, false);
        return false;
    }
    (void)register_request(realm.get(), reinterpret_cast<uv_req_t*>(&record->connect_req));
    record->pending_requests += 1;

    g_tcp_by_future.emplace(record->future, record);
    return true;
#endif
}

bool vj_task_uv_start_udp_loopback_impl(VjPromise* promise, uint64_t value_bits) {
#ifndef VJ_HAS_LIBUV
    (void)promise;
    (void)value_bits;
    return false;
#else
    if (!promise || !promise->future) return false;
    UvRealmRef const realm = active_or_current_realm(true);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (!ensure_loop_locked()) return false;
    if (future_busy_locked(promise->future)) return false;

    auto* record = new (std::nothrow) UdpLoopbackRecord();
    if (!record) return false;
    record->promise = promise;
    record->future = promise->future;
    record->value_bits = value_bits;
    record->owner_vm = vj_vm_current();
    record->realm = realm.get();
    record->server.data = record;
    record->client.data = record;
    record->send_req.data = record;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;

    if (uv_udp_init(&g_loop, &record->server) != 0) {
        record->promise = nullptr;
        record->future = nullptr;
        delete record;
        return false;
    }
    (void)register_handle(realm.get(), reinterpret_cast<uv_handle_t*>(&record->server));
    if (consume_uv_failure(VJ_TASK_UV_FAILURE_UDP_CLIENT_INIT) ||
        uv_udp_init(&g_loop, &record->client) != 0) {
        record->promise = nullptr;
        record->future = nullptr;
        (void)udp_settle_locked(record, false);
        return false;
    }
    (void)register_handle(realm.get(), reinterpret_cast<uv_handle_t*>(&record->client));
    if (uv_udp_bind(&record->server, reinterpret_cast<const sockaddr*>(&addr), 0) != 0 ||
        uv_udp_recv_start(&record->server, on_udp_alloc, on_udp_recv) != 0) {
        record->promise = nullptr;
        record->future = nullptr;
        (void)udp_settle_locked(record, false);
        return false;
    }

    sockaddr_storage bound{};
    int namelen = sizeof(bound);
    if (uv_udp_getsockname(&record->server, reinterpret_cast<sockaddr*>(&bound), &namelen) != 0) {
        record->promise = nullptr;
        record->future = nullptr;
        (void)udp_settle_locked(record, false);
        return false;
    }

    uv_buf_t const buf = uv_buf_init(record->payload, 1);
    if (uv_udp_send(&record->send_req, &record->client, &buf, 1,
                    reinterpret_cast<const sockaddr*>(&bound), on_udp_send) != 0) {
        record->promise = nullptr;
        record->future = nullptr;
        (void)udp_settle_locked(record, false);
        return false;
    }
    (void)register_request(realm.get(), reinterpret_cast<uv_req_t*>(&record->send_req));
    record->pending_requests += 1;

    g_udp_by_future.emplace(record->future, record);
    return true;
#endif
}

bool vj_task_uv_cancel_for_future_impl(VjFuture* future) {
#ifndef VJ_HAS_LIBUV
    (void)future;
    return false;
#else
    if (!future) return false;
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    auto timer_it = g_timer_by_future.find(future);
    if (timer_it != g_timer_by_future.end() && (timer_it->second != nullptr)) {
        TimerRecord* record = timer_it->second;
        if (!record->armed || record->closing) return false;
        (void)uv_timer_stop(&record->handle);
        finish_timer_locked(record, false);
        return true;
    }
    auto work_it = g_work_by_future.find(future);
    if (work_it != g_work_by_future.end() && (work_it->second != nullptr)) {
        WorkRecord* record = work_it->second;
        if (record->closing || record->cancelled) return false;
        record->cancelled = true;
        close_work_deadline_timer_locked(record);
        if (!record->dedicated_executor) {
            (void)uv_cancel(reinterpret_cast<uv_req_t*>(&record->req));
        }
        return true;
    }
    auto tcp_it = g_tcp_by_future.find(future);
    if (tcp_it != g_tcp_by_future.end() && (tcp_it->second != nullptr)) {
        TcpLoopbackRecord* record = tcp_it->second;
        if (record->settled || record->cancelled) return false;
        record->cancelled = true;
        tcp_settle_locked(record, false);
        return true;
    }
    auto udp_it = g_udp_by_future.find(future);
    if (udp_it != g_udp_by_future.end() && (udp_it->second != nullptr)) {
        UdpLoopbackRecord* record = udp_it->second;
        if (record->settled || record->cancelled) return false;
        record->cancelled = true;
        udp_settle_locked(record, false);
        return true;
    }
    return false;
#endif
}

void vj_task_uv_detach_future_impl(VjFuture* future) {
#ifndef VJ_HAS_LIBUV
    (void)future;
#else
    if (!future) return;
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    auto timer_it = g_timer_by_future.find(future);
    if (timer_it != g_timer_by_future.end() && (timer_it->second != nullptr)) {
        TimerRecord* record = timer_it->second;
        if (record->closing) return;
        (void)uv_timer_stop(&record->handle);
        finish_timer_locked(record, false);
        return;
    }
    auto work_it = g_work_by_future.find(future);
    if (work_it != g_work_by_future.end() && (work_it->second != nullptr)) {
        WorkRecord* record = work_it->second;
        if (record->closing) return;
        record->cancelled = true;
        close_work_deadline_timer_locked(record);
        if (!record->dedicated_executor) {
            (void)uv_cancel(reinterpret_cast<uv_req_t*>(&record->req));
        }
        return;
    }
    auto tcp_it = g_tcp_by_future.find(future);
    if (tcp_it != g_tcp_by_future.end() && (tcp_it->second != nullptr)) {
        TcpLoopbackRecord* record = tcp_it->second;
        if (record->settled) return;
        record->cancelled = true;
        tcp_settle_locked(record, false);
        return;
    }
    auto udp_it = g_udp_by_future.find(future);
    if (udp_it != g_udp_by_future.end() && (udp_it->second != nullptr)) {
        UdpLoopbackRecord* record = udp_it->second;
        if (record->settled) return;
        record->cancelled = true;
        udp_settle_locked(record, false);
    }
#endif
}

void vj_task_uv_cleanup_impl(void) {
#ifndef VJ_HAS_LIBUV
    return;
#else
    std::vector<VjVM*> owners;
    {
        std::lock_guard<std::mutex> const lock(uv_realms_mutex());
        owners.reserve(uv_realms().size());
        for (const auto& entry : uv_realms()) owners.push_back(entry.first);
    }
    for (VjVM* owner : owners) {
        (void)vj_task_uv_begin_shutdown_vm_impl(owner);
        vj_task_uv_cleanup_vm_impl(owner);
    }
#endif
}

bool vj_task_uv_begin_shutdown_vm_impl(VjVM* vm) {
#ifndef VJ_HAS_LIBUV
    (void)vm;
    return true;
#else
    UvRealmRef const realm = find_realm(vm);
    if (!realm) return true;
    if (!realm_is_owner_thread(realm.get())) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (realm->phase == UvRealmPhase::Closed) return true;
    realm->phase = UvRealmPhase::Closing;
    return true;
#endif
}

void vj_task_uv_cleanup_vm_impl(VjVM* vm) {
#ifndef VJ_HAS_LIBUV
    (void)vm;
    return;
#else
    UvRealmRef const realm = find_realm(vm);
    if (!realm || !realm_is_owner_thread(realm.get())) return;
    UvRealmScope const realm_scope(realm.get());
    std::vector<VjFuture*> futures;
    std::vector<std::pair<void*, VjTaskUvRealmResourceShutdownFn>> resources;
    bool loop_ready = false;
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        if (realm->phase == UvRealmPhase::Closed) return;
        realm->phase = UvRealmPhase::Closing;
        loop_ready = g_loop_ready;
        if (!loop_ready) realm->phase = UvRealmPhase::Closed;
        futures.reserve(g_timer_by_future.size() + g_work_by_future.size() +
                        g_tcp_by_future.size() + g_udp_by_future.size());
        for (const auto& entry : g_timer_by_future) futures.push_back(entry.first);
        for (const auto& entry : g_work_by_future) futures.push_back(entry.first);
        for (const auto& entry : g_tcp_by_future) futures.push_back(entry.first);
        for (const auto& entry : g_udp_by_future) futures.push_back(entry.first);
        resources.reserve(realm->resources.size());
        for (const auto& entry : realm->resources) resources.push_back(entry);
        realm->resources.clear();

        for (CallbackTimerRecord* record : g_callback_timers) {
            if (!record || record->closing) continue;
            record->closing = true;
            record->fn = nullptr;
            record->user_data = nullptr;
            (void)uv_timer_stop(&record->handle);
            (void)close_handle_once(realm.get(),
                                    reinterpret_cast<uv_handle_t*>(&record->handle),
                                    on_callback_timer_closed);
        }
        for (ImmediateRecord* record : g_immediates) {
            if (!record || record->closing) continue;
            record->closing = true;
            record->fn = nullptr;
            record->user_data = nullptr;
            (void)uv_check_stop(&record->check);
            (void)uv_idle_stop(&record->idle);
            close_immediate_handles(record);
        }
    }
    for (const auto& [resource, shutdown_fn] : resources) {
        shutdown_fn(resource);
    }
    if (!loop_ready) {
        erase_realm(vm, realm.get());
        return;
    }
    // No DB worker may publish into a realm after its loop and wakeup handles
    // are closed.  Drain the dedicated executor before beginning owner-side
    // future cancellation and loop teardown.
    DbExecutor::instance().drain();
    if (realm->db_completion_ready) {
        // The worker may have queued completion records immediately before
        // drain returned. Consume them while the owner VM and realm are still
        // valid; closing the async handle first would strand WorkRecord and
        // Promise ownership.
        on_db_completion(&realm->db_completion);
    }
    for (VjFuture* future : futures) {
        vj_task_uv_detach_future_impl(future);
    }
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        if (realm->shutdown_wakeup_poll_ready) {
            (void)uv_poll_stop(&realm->shutdown_wakeup_poll);
            if (close_handle_once(
                    realm.get(),
                    reinterpret_cast<uv_handle_t*>(&realm->shutdown_wakeup_poll),
                    on_shutdown_wakeup_poll_closed)) {
                realm->shutdown_wakeup_poll_ready = false;
            }
        }
        if (g_wakeup_ready &&
            close_handle_once(realm.get(), reinterpret_cast<uv_handle_t*>(&g_wakeup),
                              on_wakeup_closed)) {
            g_wakeup_ready = false;
        }
        if (realm->db_completion_ready &&
            close_handle_once(realm.get(),
                              reinterpret_cast<uv_handle_t*>(&realm->db_completion),
                              on_wakeup_closed)) {
            realm->db_completion_ready = false;
        }
    }
    (void)uv_run(&g_loop, UV_RUN_DEFAULT);
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        if (!g_loop_ready || !realm->live_handles.empty() ||
            !realm->live_requests.empty() || uv_loop_alive(&g_loop) ||
            uv_loop_close(&g_loop) != 0) return;
        g_loop_ready = false;
        g_wakeup_pending.store(false, std::memory_order_release);
        realm->phase = UvRealmPhase::Closed;
    }
    erase_realm(vm, realm.get());
#endif
}

size_t vj_task_uv_pump_impl(void) {
#ifndef VJ_HAS_LIBUV
    return 0;
#else
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return 0;
    UvRealmScope const realm_scope(realm.get());
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        if (!g_loop_ready || realm->phase != UvRealmPhase::Open) return 0;
    }
    // Side-effect pump only. Never report fake progress: returning a constant
    // non-zero made owner drainUntilIdle spin forever once the loop was ready
    // (host_pump counted this as work every turn).
    (void)uv_run(&g_loop, UV_RUN_NOWAIT);
    return 0;
#endif
}

bool vj_task_uv_loop_alive_impl(void) {
#ifndef VJ_HAS_LIBUV
    return false;
#else
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (!g_loop_ready) return false;
    return uv_loop_alive(&g_loop) != 0;
#endif
}

bool vj_task_uv_has_pending_work_impl(void) {
#ifndef VJ_HAS_LIBUV
    return false;
#else
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (!g_loop_ready || realm->phase != UvRealmPhase::Open) return false;
    return !realm->live_requests.empty() || !realm->timer_by_future.empty() ||
           !realm->work_by_future.empty() || !realm->tcp_by_future.empty() ||
           !realm->udp_by_future.empty() || !realm->callback_timers.empty() ||
           !realm->immediates.empty();
#endif
}

bool vj_task_uv_has_pending_language_work_impl(void) {
#ifndef VJ_HAS_LIBUV
    return false;
#else
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (!g_loop_ready || realm->phase != UvRealmPhase::Open) return false;
    // HTTP transport writes are tracked in live_requests too, but they are
    // progressed by the owner HTTP poll itself. Only language-owned futures
    // should force the VM request loop to use its bounded async wait.
    return !realm->timer_by_future.empty() || !realm->work_by_future.empty() ||
           !realm->tcp_by_future.empty() || !realm->udp_by_future.empty() ||
           !realm->callback_timers.empty() || !realm->immediates.empty() ||
           realm->db_pending.load(std::memory_order_acquire) != 0;
#endif
}

bool vj_task_uv_schedule_timeout_handle_impl(
    int64_t delay_ms, VjTaskUvCallbackFn fn, void* user_data,
    VjTaskUvTimeoutHandle* output) {
#ifndef VJ_HAS_LIBUV
    (void)delay_ms;
    (void)fn;
    (void)user_data;
    if (output) *output = VJ_TASK_UV_TIMEOUT_INVALID;
    return false;
#else
    if (output) *output = VJ_TASK_UV_TIMEOUT_INVALID;
    if (!fn || !output || delay_ms < 0) return false;
    UvRealmRef const realm = active_or_current_realm(true);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (!ensure_loop_locked()) return false;

    auto* record = new (std::nothrow) CallbackTimerRecord();
    if (!record) return false;
    record->fn = fn;
    record->user_data = user_data;
    record->owner_vm = vj_vm_current();
    record->realm = realm.get();
    record->handle.data = record;
    if (uv_timer_init(&g_loop, &record->handle) != 0) {
        delete record;
        return false;
    }
    (void)register_handle(realm.get(), reinterpret_cast<uv_handle_t*>(&record->handle));
    g_callback_timers.insert(record);
    if (uv_timer_start(&record->handle, on_callback_timer, static_cast<uint64_t>(delay_ms), 0) !=
        0) {
        record->closing = true;
        (void)close_handle_once(realm.get(),
                                reinterpret_cast<uv_handle_t*>(&record->handle),
                                on_callback_timer_closed);
        return false;
    }
    *output = static_cast<VjTaskUvTimeoutHandle>(
        reinterpret_cast<uintptr_t>(record));
    return true;
#endif
}

bool vj_task_uv_schedule_timeout_impl(int64_t delay_ms, VjTaskUvCallbackFn fn,
                                      void* user_data) {
    VjTaskUvTimeoutHandle handle = VJ_TASK_UV_TIMEOUT_INVALID;
    return vj_task_uv_schedule_timeout_handle_impl(
        delay_ms, fn, user_data, &handle);
}

bool vj_task_uv_cancel_timeout_handle_impl(VjTaskUvTimeoutHandle handle) {
#ifndef VJ_HAS_LIBUV
    (void)handle;
    return false;
#else
    if (handle == VJ_TASK_UV_TIMEOUT_INVALID) return false;
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    auto* const record = reinterpret_cast<CallbackTimerRecord*>(
        static_cast<uintptr_t>(handle));
    if (!record || record->realm != realm.get() ||
        !g_callback_timers.contains(record) || record->closing) {
        return false;
    }
    record->closing = true;
    record->fn = nullptr;
    record->user_data = nullptr;
    (void)uv_timer_stop(&record->handle);
    return close_handle_once(
        realm.get(), reinterpret_cast<uv_handle_t*>(&record->handle),
        on_callback_timer_closed);
#endif
}

bool vj_task_uv_schedule_immediate_impl(VjTaskUvCallbackFn fn, void* user_data) {
#ifndef VJ_HAS_LIBUV
    (void)fn;
    (void)user_data;
    return false;
#else
    if (!fn) return false;
    UvRealmRef const realm = active_or_current_realm(true);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (!ensure_loop_locked()) return false;

    auto* record = new (std::nothrow) ImmediateRecord();
    if (!record) return false;
    record->fn = fn;
    record->user_data = user_data;
    record->owner_vm = vj_vm_current();
    record->realm = realm.get();
    record->check.data = record;
    record->idle.data = record;
    if (uv_check_init(&g_loop, &record->check) != 0) {
        delete record;
        return false;
    }
    (void)register_handle(realm.get(), reinterpret_cast<uv_handle_t*>(&record->check));
    g_immediates.insert(record);
    if (consume_uv_failure(VJ_TASK_UV_FAILURE_IMMEDIATE_IDLE_INIT) ||
        uv_idle_init(&g_loop, &record->idle) != 0) {
        record->closing = true;
        close_immediate_handles(record);
        return false;
    }
    (void)register_handle(realm.get(), reinterpret_cast<uv_handle_t*>(&record->idle));
    if (uv_check_start(&record->check, on_immediate_check) != 0 ||
        uv_idle_start(&record->idle, on_immediate_idle) != 0) {
        record->closing = true;
        close_immediate_handles(record);
        return false;
    }
    return true;
#endif
}

bool vj_task_uv_run_once_impl(void) {
#ifndef VJ_HAS_LIBUV
    return false;
#else
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        if (!g_loop_ready || realm->phase != UvRealmPhase::Open) return false;
    }
    // May block until the next timer/IO/check event.
    (void)uv_run(&g_loop, UV_RUN_ONCE);
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        return g_loop_ready && uv_loop_alive(&g_loop) != 0;
    }
#endif
}

bool vj_task_uv_run_once_for_impl(int64_t timeout_ms) {
#ifndef VJ_HAS_LIBUV
    (void)timeout_ms;
    return false;
#else
    if (timeout_ms < 0) return false;
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    if (timeout_ms == 0) {
        {
            std::lock_guard<std::mutex> const lock(g_uv_mutex);
            if (!g_loop_ready || realm->phase != UvRealmPhase::Open) return false;
        }
        (void)uv_run(&g_loop, UV_RUN_NOWAIT);
        return true;
    }

    BoundedRunTimerRecord timer;
    timer.realm = realm.get();
    timer.handle.data = &timer;
    bool start_failed = false;
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        if (!g_loop_ready || realm->phase != UvRealmPhase::Open) return false;
        auto* const timer_handle = reinterpret_cast<uv_handle_t*>(&timer.handle);
        if (!register_handle(realm.get(), timer_handle)) return false;
        if (uv_timer_init(&g_loop, &timer.handle) != 0) {
            unregister_handle(realm.get(), timer_handle);
            return false;
        }
        if (uv_timer_start(&timer.handle, on_bounded_run_timer,
                                  static_cast<uint64_t>(timeout_ms), 0) != 0) {
            (void)close_handle_once(realm.get(),
                                    timer_handle,
                                    on_bounded_run_timer_closed);
            start_failed = true;
        }
    }
    if (start_failed) {
        (void)uv_run(&g_loop, UV_RUN_NOWAIT);
        return false;
    }

    (void)uv_run(&g_loop, UV_RUN_ONCE);
    {
        std::lock_guard<std::mutex> const lock(g_uv_mutex);
        (void)uv_timer_stop(&timer.handle);
        (void)close_handle_once(realm.get(),
                                reinterpret_cast<uv_handle_t*>(&timer.handle),
                                on_bounded_run_timer_closed);
    }
    while (!timer.closed) (void)uv_run(&g_loop, UV_RUN_NOWAIT);
    return true;
#endif
}

bool vj_task_uv_wakeup_impl(void) {
#ifndef VJ_HAS_LIBUV
    return false;
#else
    UvRealmRef realm = active_or_current_realm(false, false);
    // Native integrated runtimes intentionally have no VjVM and completion
    // callbacks can run on a worker thread without the owner thread's TLS
    // realm.  The old lookup therefore dropped the wakeup silently, leaving
    // a native owner blocked in transport polling until unrelated traffic.
    // Resolve the process-owned native realm explicitly; VM realms continue
    // to use the active/current lookup above.
    if (!realm) {
        std::lock_guard<std::mutex> const realms_lock(uv_realms_mutex());
        auto const it = uv_realms().find(nullptr);
        if (it != uv_realms().end()) realm = it->second;
    }
    if (!realm) return false;
    if (VjTaskUvWakeupLeaseHook const hook =
            uv_wakeup_lease_hook().load(std::memory_order_acquire)) {
        hook(uv_wakeup_lease_hook_data().load(std::memory_order_acquire));
    }
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (!g_loop_ready || !g_wakeup_ready || realm->phase != UvRealmPhase::Open) return false;
    if (g_wakeup_pending.exchange(true, std::memory_order_acq_rel)) return true;
    int const result = uv_async_send(&g_wakeup);
    if (result != 0) g_wakeup_pending.store(false, std::memory_order_release);
    return result == 0;
#endif
}

bool vj_task_uv_wakeup_for_vm_impl(VjVM* vm) {
#ifndef VJ_HAS_LIBUV
    (void)vm;
    return false;
#else
    UvRealmRef const realm = find_realm(vm);
    if (!realm) return false;
    if (VjTaskUvWakeupLeaseHook const hook =
            uv_wakeup_lease_hook().load(std::memory_order_acquire)) {
        hook(uv_wakeup_lease_hook_data().load(std::memory_order_acquire));
    }
    std::lock_guard<std::mutex> const lock(realm->mutex);
    if (!realm->loop_ready || !realm->wakeup_ready ||
        realm->phase != UvRealmPhase::Open) return false;
    // A completion may be published while the owner is inside UV_RUN_ONCE,
    // including from a callback running on the owner thread. The readiness
    // queue is process-local and does not interrupt that poll by itself, so
    // every completion must publish the async wakeup. This keeps a completed
    // response from waiting for unrelated socket traffic before the owner
    // returns to process_ready.
    if (realm->wakeup_pending.exchange(true, std::memory_order_acq_rel)) return true;
    int const result = uv_async_send(&realm->wakeup);
    if (result != 0) realm->wakeup_pending.store(false, std::memory_order_release);
    return result == 0;
#endif
}

bool vj_task_uv_register_realm_resource_impl(
    void* resource, VjTaskUvRealmResourceShutdownFn shutdown_fn) {
#ifndef VJ_HAS_LIBUV
    (void)resource;
    (void)shutdown_fn;
    return false;
#else
    if (!resource || !shutdown_fn) return false;
    UvRealmRef const realm = active_or_current_realm(true);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (realm->phase != UvRealmPhase::Open) return false;
    return realm->resources.emplace(resource, shutdown_fn).second;
#endif
}

bool vj_task_uv_unregister_realm_resource_impl(void* resource) {
#ifndef VJ_HAS_LIBUV
    (void)resource;
    return false;
#else
    if (!resource) return false;
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    if (realm->phase != UvRealmPhase::Open) return false;
    return realm->resources.erase(resource) == 1;
#endif
}

bool vj_task_uv_has_open_owner_realm_impl(void) {
#ifndef VJ_HAS_LIBUV
    return false;
#else
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    return realm->phase == UvRealmPhase::Open;
#endif
}

bool vj_task_uv_with_open_owner_realm_impl(VjTaskUvRealmVisitFn visit,
                                            void* user_data) {
#ifndef VJ_HAS_LIBUV
    (void)visit;
    (void)user_data;
    return false;
#else
    return visit_owner_realm(UvRealmVisitMode::Open, visit, user_data);
#endif
}

bool vj_task_uv_with_closing_owner_realm_impl(VjTaskUvRealmVisitFn visit,
                                               void* user_data) {
#ifndef VJ_HAS_LIBUV
    (void)visit;
    (void)user_data;
    return false;
#else
    return visit_owner_realm(UvRealmVisitMode::Closing, visit, user_data);
#endif
}

bool vj_task_uv_with_owner_callback_realm_impl(VjTaskUvRealmVisitFn visit,
                                                void* user_data) {
#ifndef VJ_HAS_LIBUV
    (void)visit;
    (void)user_data;
    return false;
#else
    return visit_owner_realm(UvRealmVisitMode::Callback, visit, user_data);
#endif
}

bool vj_task_uv_complete_realm_handle_close_impl(uv_handle_s* handle) {
#ifndef VJ_HAS_LIBUV
    (void)handle;
    return false;
#else
    if (!handle) return false;
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    auto* const uv_handle = reinterpret_cast<uv_handle_t*>(handle);
    if (!realm->closing_handles.contains(uv_handle) ||
        !realm->live_handles.contains(uv_handle)) {
        return false;
    }
    complete_handle_close(realm.get(), uv_handle);
    return true;
#endif
}

bool vj_task_uv_complete_realm_request_impl(uv_req_s* request) {
#ifndef VJ_HAS_LIBUV
    (void)request;
    return false;
#else
    if (!request) return false;
    UvRealmRef const realm = active_or_current_realm(false);
    if (!realm) return false;
    UvRealmScope const realm_scope(realm.get());
    std::lock_guard<std::mutex> const lock(g_uv_mutex);
    auto* const uv_request = reinterpret_cast<uv_req_t*>(request);
    if (!realm->live_requests.contains(uv_request)) return false;
    complete_request(realm.get(), uv_request);
    return true;
#endif
}

void vj_task_uv_set_wakeup_lease_hook_impl(VjTaskUvWakeupLeaseHook hook,
                                           void* user_data) {
#ifndef VJ_HAS_LIBUV
    (void)hook;
    (void)user_data;
#else
    uv_wakeup_lease_hook_data().store(user_data, std::memory_order_release);
    uv_wakeup_lease_hook().store(hook, std::memory_order_release);
#endif
}

size_t vj_task_uv_realm_count_impl(void) {
#ifndef VJ_HAS_LIBUV
    return 0;
#else
    std::lock_guard<std::mutex> const lock(uv_realms_mutex());
    return uv_realms().size();
#endif
}

bool vj_task_uv_ledger_stats_impl(VjTaskUvLedgerStats* out_stats) {
    if (!out_stats) return false;
#ifndef VJ_HAS_LIBUV
    *out_stats = {};
    return true;
#else
    UvLedgerTotals& totals = uv_ledger_totals();
    out_stats->handles_registered =
        totals.handles_registered.load(std::memory_order_relaxed);
    out_stats->handles_closed = totals.handles_closed.load(std::memory_order_relaxed);
    out_stats->requests_registered =
        totals.requests_registered.load(std::memory_order_relaxed);
    out_stats->requests_completed =
        totals.requests_completed.load(std::memory_order_relaxed);
    out_stats->duplicate_close_requests =
        totals.duplicate_close_requests.load(std::memory_order_relaxed);
    UvWorkAdmission& admission = uv_work_admission();
    out_stats->work_pending = admission.pending.load(std::memory_order_acquire);
    out_stats->work_capacity = VJ_TASK_UV_WORK_QUEUE_CAPACITY;
    out_stats->work_submitted =
        admission.submitted.load(std::memory_order_relaxed);
    out_stats->work_completed =
        admission.completed.load(std::memory_order_relaxed);
    out_stats->work_rejected_saturated =
        admission.rejected_saturated.load(std::memory_order_relaxed);
    out_stats->work_deadline_expired =
        admission.deadline_expired.load(std::memory_order_relaxed);
    return true;
#endif
}

void vj_task_uv_fail_next_impl(VjTaskUvFailurePoint point) {
#ifndef VJ_HAS_LIBUV
    (void)point;
#else
    uv_failure_point().store(static_cast<uint32_t>(point), std::memory_order_release);
#endif
}

} // namespace vj::stdlib

#undef vj_task_uv_available
#undef vj_task_uv_start_work
#undef vj_task_uv_start_work_with_deadline
#undef vj_task_uv_start_timer
#undef vj_task_uv_start_pool_result
#undef vj_task_uv_start_tcp_loopback
#undef vj_task_uv_start_udp_loopback
#undef vj_task_uv_cancel_for_future
#undef vj_task_uv_detach_future
#undef vj_task_uv_begin_shutdown_vm
#undef vj_task_uv_cleanup_vm
#undef vj_task_uv_pump
#undef vj_task_uv_loop_alive
#undef vj_task_uv_schedule_timeout
#undef vj_task_uv_schedule_timeout_handle
#undef vj_task_uv_cancel_timeout_handle
#undef vj_task_uv_schedule_immediate
#undef vj_task_uv_run_once
#undef vj_task_uv_run_once_for
#undef vj_task_uv_register_realm_resource
#undef vj_task_uv_unregister_realm_resource
#undef vj_task_uv_has_open_owner_realm
#undef vj_task_uv_with_open_owner_realm
#undef vj_task_uv_with_closing_owner_realm
#undef vj_task_uv_with_owner_callback_realm
#undef vj_task_uv_complete_realm_handle_close
#undef vj_task_uv_complete_realm_request
#undef vj_task_uv_realm_count
#undef vj_task_uv_ledger_stats
#undef vj_task_uv_fail_next
