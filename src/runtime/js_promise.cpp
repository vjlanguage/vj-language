/**
 * @file js_promise.cpp
 * @brief Node-aligned language Promise (Phase 2 / P1–P2).
 */

#include "../utils/vj_alloc.hpp"
#include "vj/runtime/diagnostic_config.hpp"

#include "vj/js_promise.hpp"
#include "vj/event_loop.hpp"
#include "vj/runtime/event_loop_impl.hpp"
#include "vj/runtime/async_impl.hpp"
#include "vj/value.hpp"
#include "vj/vm.hpp"
#include "vm/vm_context_internal.hpp"

#include <algorithm>
#include <cstdio>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <new>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "runtime_callbacks.hpp"
#include "vj/runtime/js_promise_impl.hpp"

namespace vj::runtime {
bool js_promise_resolve_impl(VjJsPromiseHandle handle, uint64_t value_bits);
bool js_promise_reject_impl(VjJsPromiseHandle handle, uint64_t reason_bits);
bool js_promise_is_handle_impl(VjJsPromiseHandle handle);
void js_promise_release_impl(VjJsPromiseHandle handle, const char* owner);
}  // namespace vj::runtime

namespace {

struct JsReaction {
    uint64_t on_fulfilled_bits = 0;
    uint64_t on_rejected_bits = 0;
    VjJsPromiseHandle derived = 0;
    bool is_finally = false;
    uint64_t on_finally_bits = 0;
};

struct SettleSubscriber {
    VjJsPromiseSettleFn* fn = nullptr;
    void* user_data = nullptr;
    VjJsPromiseHandle owner = 0;
};

struct JsPromiseRecord {
    VjVM* owner_vm = nullptr;
    VjJsPromiseCallFn* call_fn = nullptr;
    void* call_ctx = nullptr;
    VjJsPromiseState state = VJ_JS_PROMISE_PENDING;
    uint64_t result_bits = 0;
    int refs = 1;
    bool handled = false;
    bool unhandled_reported = false;
    std::vector<JsReaction> reactions;
    std::vector<SettleSubscriber> settle_subs;
    vj::runtime::VjHttpResponseSink* response_sink = nullptr;
    VjFuture* native_async_future = nullptr;
    VjAsyncOwnership result_ownership{};
    bool result_owned = false;
    JsPromiseRecord* deferred_destroy_next = nullptr;
};

struct ReactionJob {
    VjVM* owner_vm = nullptr;
    VjJsPromiseCallFn* call_fn = nullptr;
    void* call_ctx = nullptr;
    VjJsPromiseState settled_state = VJ_JS_PROMISE_PENDING;
    uint64_t settled_bits = 0;
    JsReaction reaction{};
    vj::runtime::VjHttpResponseSink* response_sink = nullptr;
};

// Reaction jobs are implementation records. Their callback, settled value,
// and derived Promise remain independently owned by the Promise and event
// loop boundaries, so a completed job can be reused after it leaves the
// pending-root set. Keep this pool under promise_lock(): reactions may be
// created by an external completion thread, while the owner thread consumes
// them later. A bounded pool preserves that cross-thread contract and falls
// back to the ordinary heap path when saturated.
class ReactionJobPool {
public:
    static constexpr std::size_t kMaxEntries = 128;

    ~ReactionJobPool() {
        for (std::size_t index = 0; index < count_; ++index) delete entries_[index];
    }

    ReactionJob* take() {
        if (count_ == 0) return new (std::nothrow) ReactionJob{};
        ReactionJob* const job = entries_[--count_];
        entries_[count_] = nullptr;
        *job = ReactionJob{};
        return job;
    }

    bool recycle(ReactionJob* job) noexcept {
        if (!job || count_ == kMaxEntries) return false;
        *job = ReactionJob{};
        entries_[count_++] = job;
        return true;
    }

private:
    std::array<ReactionJob*, kMaxEntries> entries_{};
    std::size_t count_ = 0;
};

ReactionJobPool& reaction_job_pool() {
    static ReactionJobPool pool;
    return pool;
}

std::mutex& promise_lock() {
    static std::mutex lock;
    return lock;
}

std::unordered_map<VjJsPromiseHandle, JsPromiseRecord*>& promises() {
    static std::unordered_map<VjJsPromiseHandle, JsPromiseRecord*> records;
    return records;
}

// A settled promise moves its reactions out of JsPromiseRecord and into the
// event-loop queue. Keep the callback identities rooted for that interval;
// otherwise a closure with captures can be collected before its microtask
// starts, leaving only a stale tagged pointer in ReactionJob.
std::unordered_set<ReactionJob*>& pending_reaction_jobs() {
    static std::unordered_set<ReactionJob*> jobs;
    return jobs;
}

VjJsPromiseHandle g_next_handle = 1;
uint64_t g_unhandled_rejection_handler_bits = 0;

std::unordered_map<VjVM*, uint64_t>& unhandled_rejection_handlers() {
    static std::unordered_map<VjVM*, uint64_t> handlers;
    return handlers;
}

thread_local VjJsPromiseCallFn* g_call_fn = nullptr;
thread_local void* g_call_ctx = nullptr;

JsPromiseRecord* get_locked(VjJsPromiseHandle handle) {
    auto it = promises().find(handle);
    if (it == promises().end()) return nullptr;
    return it->second;
}

void trace_promise_ref_event(const char* event, VjJsPromiseHandle handle,
                             int refs, const char* owner) {
    const auto& path = vj::runtime::runtime_diagnostic_config()
                           .js_promise_reference_trace_file;
    if (path.empty()) return;
    FILE* const output = std::fopen(path.c_str(), "a");
    if (!output) return;
    std::fprintf(output,
                 "{\"event\":\"%s\",\"handle\":%lld,"
                 "\"refs\":%d,\"owner\":\"%s\"}\n",
                 event, static_cast<long long>(handle), refs, owner ? owner : "");
    std::fclose(output);
}

void release_ref_locked(VjJsPromiseHandle handle, const char* owner,
                        JsPromiseRecord** deferred_destroy_head) {
    auto it = promises().find(handle);
    if (it == promises().end() || !it->second) return;
    JsPromiseRecord* const record = it->second;
    if (!record || record->refs <= 0) return;
    --record->refs;
    trace_promise_ref_event("release_state", handle, record->refs, owner);
    if (record->refs != 0) return;
    promises().erase(it);
    record->deferred_destroy_next = *deferred_destroy_head;
    *deferred_destroy_head = record;
}

void destroy_deferred_records(JsPromiseRecord* records) {
    while (records) {
        JsPromiseRecord* const record = records;
        records = record->deferred_destroy_next;
        if (record->native_async_future) {
            vj::runtime::future_release_impl(record->native_async_future);
        }
        if (record->result_owned && record->result_ownership.release_value) {
            record->result_ownership.release_value(
                record->result_bits, record->result_ownership.user_data);
        }
        for (const JsReaction& reaction : record->reactions) {
            if (reaction.derived > 0) {
                std::lock_guard<std::mutex> const guard(promise_lock());
                release_ref_locked(reaction.derived,
                                   "destroyed-pending-reaction", &records);
            }
        }
        for (const SettleSubscriber& subscriber : record->settle_subs) {
            if (subscriber.owner > 0) {
                std::lock_guard<std::mutex> const guard(promise_lock());
                release_ref_locked(subscriber.owner,
                                   "destroyed-pending-subscriber", &records);
            }
        }
        delete record;
    }
}

void retain_locked(VjJsPromiseHandle handle, const char* owner) {
    JsPromiseRecord* record = get_locked(handle);
    if (!record) return;
    ++record->refs;
    trace_promise_ref_event("retain_state", handle, record->refs, owner);
}

static void reaction_trampoline(void* user_data);

static void discard_reaction_job(void* user_data) {
    auto* job = static_cast<ReactionJob*>(user_data);
    if (!job) return;
    VjJsPromiseHandle const derived = job->reaction.derived;
    bool recycle = false;
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        pending_reaction_jobs().erase(job);
        recycle = reaction_job_pool().recycle(job);
    }
    if (!recycle) delete job;
    if (derived > 0) {
        vj::runtime::js_promise_release_impl(derived, "reaction-job-discard");
    }
}

/** Caller must hold promise_lock(). */
void enqueue_reaction_job_locked(const ReactionJob& job,
                                 bool transfers_derived_reference,
                                 JsPromiseRecord** deferred_destroy_head) {
    auto* heap_job = reaction_job_pool().take();
    if (!heap_job) {
        if (transfers_derived_reference) {
            release_ref_locked(job.reaction.derived, "reaction-job-allocation-failure",
                               deferred_destroy_head);
        }
        return;
    }
    *heap_job = job;
    pending_reaction_jobs().insert(heap_job);
    if (!transfers_derived_reference) {
        retain_locked(heap_job->reaction.derived, "reaction-job");
    }
    if (!vj::runtime::microtask_enqueue_for_vm_owned_impl(
            heap_job->owner_vm, reaction_trampoline, heap_job,
            discard_reaction_job)) {
        VjJsPromiseHandle const derived = heap_job->reaction.derived;
        pending_reaction_jobs().erase(heap_job);
        release_ref_locked(derived, "reaction-job-enqueue-failure",
                           deferred_destroy_head);
        if (!reaction_job_pool().recycle(heap_job)) delete heap_job;
    }
}

void schedule_reactions_locked(JsPromiseRecord* record,
                               JsPromiseRecord** deferred_destroy_head) {
    if (!record || record->state == VJ_JS_PROMISE_PENDING) return;
    for (const JsReaction& reaction : record->reactions) {
        ReactionJob job{};
        job.owner_vm = record->owner_vm;
        job.call_fn = record->call_fn;
        job.call_ctx = record->call_ctx;
        job.settled_state = record->state;
        job.settled_bits = record->result_bits;
        job.reaction = reaction;
        job.response_sink = record->response_sink;
        enqueue_reaction_job_locked(job, true, deferred_destroy_head);
    }
    record->reactions.clear();
}

bool settle_locked(JsPromiseRecord* record, VjJsPromiseState state, uint64_t bits,
                   std::vector<SettleSubscriber>& out_subs,
                   JsPromiseRecord** deferred_destroy_head) {
    if (!record || record->state != VJ_JS_PROMISE_PENDING) return false;
    record->state = state;
    record->result_bits = bits;
    // A native Promise result may outlive the task error/future that produced
    // it. Keep the result reachable for the entire Promise lifetime, matching
    // V8's heap-owned Promise result slot rather than relying on the caller's
    // temporary activation to keep a managed value alive.
    record->result_ownership = vj::runtime::async_ownership_snapshot_impl();
    if (record->result_ownership.retain_value) {
        record->result_ownership.retain_value(bits, record->result_ownership.user_data);
        record->result_owned = true;
    }
    // Any attached reaction or settle subscriber observes the outcome (Node:
    // then/await makes the parent handled; rejection may forward to derived).
    if (!record->reactions.empty() || !record->settle_subs.empty() ||
        state == VJ_JS_PROMISE_FULFILLED) {
        record->handled = true;
    }
    out_subs.swap(record->settle_subs);
    schedule_reactions_locked(record, deferred_destroy_head);
    return true;
}

void notify_settle_subs(const std::vector<SettleSubscriber>& subs, bool fulfilled,
                        uint64_t bits) {
    for (const SettleSubscriber& sub : subs) {
        if (sub.fn) sub.fn(sub.user_data, fulfilled, bits);
        if (sub.owner > 0) {
            vj::runtime::js_promise_release_impl(sub.owner, "settle-subscriber");
        }
    }
}

void attach_then_locked(JsPromiseRecord* parent, const JsReaction& reaction,
                        JsPromiseRecord** deferred_destroy_head) {
    if (!parent) return;
    parent->handled = true;
    if (parent->state == VJ_JS_PROMISE_PENDING) {
        retain_locked(reaction.derived, "pending-reaction-list");
        parent->reactions.push_back(reaction);
        return;
    }
    ReactionJob job{};
    job.owner_vm = parent->owner_vm;
    job.call_fn = parent->call_fn;
    job.call_ctx = parent->call_ctx;
    job.settled_state = parent->state;
    job.settled_bits = parent->result_bits;
    job.reaction = reaction;
    job.response_sink = parent->response_sink;
    enqueue_reaction_job_locked(job, false, deferred_destroy_head);
}

void format_unhandled_reason(uint64_t bits, char* buf, size_t buf_len) {
    if (!buf || buf_len == 0) return;
    VjValue const reason = VjValue{.bits = bits};
    if (vj_is_string(reason)) {
        VjString* s = vj_as_string(reason);
        if (s) {
            snprintf(buf, buf_len, "%.*s", (int)s->length, s->chars);
            return;
        }
    }
    if (vj_is_int(reason)) {
        snprintf(buf, buf_len, "%lld", (long long)vj_as_int(reason));
        return;
    }
    snprintf(buf, buf_len, "(non-string rejection reason)");
}

bool host_call(VjJsPromiseCallFn* call_fn, void* call_ctx, uint64_t callable_bits,
               const uint64_t* args, int argc, uint64_t* out_bits) {
    if (!out_bits) return false;
    *out_bits = 0;
    if (callable_bits == 0 || !call_fn) return false;
    return call_fn(call_ctx, callable_bits, args, argc, out_bits);
}

void settle_derived(VjJsPromiseHandle derived, bool fulfilled, uint64_t bits) {
    if (fulfilled) {
        (void)vj::runtime::js_promise_resolve_impl(derived, bits);
    } else {
        (void)vj::runtime::js_promise_reject_impl(derived, bits);
    }
}

void run_reaction_job(const ReactionJob& job) {
    const JsReaction& reaction = job.reaction;
    VjJsPromiseHandle const derived = reaction.derived;
    if (!vj::runtime::js_promise_is_handle_impl(derived)) return;
    vj::vm::VmExecutionScope execution_scope(
        job.owner_vm, vj::vm::VmExecutionContextPolicy::ClearWhenEmpty);
    if (job.owner_vm && !execution_scope) {
        std::fprintf(stderr,
                     "VJ Promise reaction reached a non-owner VM thread\n");
        settle_derived(derived, false, 0);
        vj::runtime::js_promise_release_impl(derived, "reaction-job");
        return;
    }
    vj::runtime::VjHttpResponseSink* const previous_sink =
        vj::runtime::g_vj_http_response_sink;
    vj::runtime::g_vj_http_response_sink = job.response_sink;

    if (reaction.is_finally) {
        if (reaction.on_finally_bits != 0) {
            uint64_t ignored = 0;
            if (!host_call(job.call_fn, job.call_ctx, reaction.on_finally_bits,
                           nullptr, 0, &ignored)) {
                settle_derived(derived, false, ignored);
                vj::runtime::js_promise_release_impl(derived, "reaction-job");
                vj::runtime::g_vj_http_response_sink = previous_sink;
                return;
            }
        }
        settle_derived(derived, job.settled_state == VJ_JS_PROMISE_FULFILLED, job.settled_bits);
        vj::runtime::js_promise_release_impl(derived, "reaction-job");
        vj::runtime::g_vj_http_response_sink = previous_sink;
        return;
    }

    const bool fulfilled = job.settled_state == VJ_JS_PROMISE_FULFILLED;
    uint64_t const handler = fulfilled ? reaction.on_fulfilled_bits : reaction.on_rejected_bits;
    if (handler == 0) {
        settle_derived(derived, fulfilled, job.settled_bits);
        vj::runtime::js_promise_release_impl(derived, "reaction-job");
        vj::runtime::g_vj_http_response_sink = previous_sink;
        return;
    }

    uint64_t out = 0;
    uint64_t const arg = job.settled_bits;
    if (!host_call(job.call_fn, job.call_ctx, handler, &arg, 1, &out)) {
        settle_derived(derived, false, out);
    } else {
        // P2 minimal: resolve with return value (thenable assimilation is F-P2-02).
        settle_derived(derived, true, out);
    }
    vj::runtime::js_promise_release_impl(derived, "reaction-job");
    vj::runtime::g_vj_http_response_sink = previous_sink;
}

void reaction_trampoline(void* user_data) {
    auto* job = static_cast<ReactionJob*>(user_data);
    if (!job) return;
    run_reaction_job(*job);
    bool recycle = false;
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        pending_reaction_jobs().erase(job);
        recycle = reaction_job_pool().recycle(job);
    }
    if (!recycle) delete job;
}

void for_each_root_locked(VjVM* owner_vm, vj::runtime::JsPromiseRootCallback* fn, void* ctx) {
    if (!fn) return;
    if (owner_vm == nullptr) {
        if (g_unhandled_rejection_handler_bits != 0) {
            fn(g_unhandled_rejection_handler_bits, ctx);
        }
        for (const auto& entry : unhandled_rejection_handlers()) {
            if (entry.second != 0) fn(entry.second, ctx);
        }
    } else {
        auto handler_it = unhandled_rejection_handlers().find(owner_vm);
        if (handler_it != unhandled_rejection_handlers().end() && handler_it->second != 0) {
            fn(handler_it->second, ctx);
        }
    }
    for (const auto& entry : promises()) {
        JsPromiseRecord const* record = entry.second;
        if (!record) continue;
        if (owner_vm != nullptr && record->owner_vm != owner_vm) continue;
        if (record->state != VJ_JS_PROMISE_PENDING) {
            fn(record->result_bits, ctx);
        }
        for (const JsReaction& reaction : record->reactions) {
            if (reaction.on_fulfilled_bits) fn(reaction.on_fulfilled_bits, ctx);
            if (reaction.on_rejected_bits) fn(reaction.on_rejected_bits, ctx);
            if (reaction.on_finally_bits) fn(reaction.on_finally_bits, ctx);
        }
    }
    for (ReactionJob const* job : pending_reaction_jobs()) {
        if (!job) continue;
        if (owner_vm != nullptr && job->owner_vm != owner_vm) continue;
        if (job->reaction.on_fulfilled_bits) fn(job->reaction.on_fulfilled_bits, ctx);
        if (job->reaction.on_rejected_bits) fn(job->reaction.on_rejected_bits, ctx);
        if (job->reaction.on_finally_bits) fn(job->reaction.on_finally_bits, ctx);
        if (job->settled_bits) fn(job->settled_bits, ctx);
    }
}


static VjJsPromiseHandle promise_handle_from_value_bits(uint64_t value_bits) // NOLINT(misc-use-anonymous-namespace)
{
    // Tagged Promise objects only — bare ints must never collide with handles.
    constexpr uint64_t qnan = 0x7FF8000000000000ULL;
    constexpr uint64_t qnan_tag_mask = 0xFFF8000000000000ULL;
    constexpr uint64_t tag_mask = 0x0007000000000000ULL;
    constexpr uint64_t obj_tag = 0x0003000000000000ULL;
    constexpr uint64_t payload = 0x0000FFFFFFFFFFFFULL;
    if ((value_bits & qnan_tag_mask) == qnan && (value_bits & tag_mask) == obj_tag) {
        auto* base = std::bit_cast<VjObj*>(static_cast<uintptr_t>(value_bits & payload));
        if (base && base->type == VJ_OBJ_JS_PROMISE) {
            auto* promise = reinterpret_cast<VjJsPromiseObject*>(base);
            if (promise->handle > 0) return (VjJsPromiseHandle)promise->handle;
        }
    }
    return 0;
}
}  // namespace

namespace vj::runtime {


void js_promise_set_call_host_impl(VjJsPromiseCallFn* fn, void* ctx) {
    g_call_fn = fn;
    g_call_ctx = ctx;
}

VjJsPromiseHandle js_promise_create_impl(void) {
    auto* record = new (std::nothrow) JsPromiseRecord();
    if (!record) return 0;
    record->owner_vm = vj_vm_current();
    record->call_fn = g_call_fn;
    record->call_ctx = g_call_ctx;
    record->response_sink = vj::runtime::g_vj_http_response_sink;
    std::lock_guard<std::mutex> const guard(promise_lock());
    VjJsPromiseHandle handle = g_next_handle++;
    if (handle == 0) handle = g_next_handle++;
    promises().emplace(handle, record);
    trace_promise_ref_event("create_state", handle, record->refs, "public-create");
    return handle;
}

static VjJsPromiseHandle js_promise_create_owned_impl(VjVM* owner_vm,
                                                       VjJsPromiseCallFn* call_fn,
                                                       void* call_ctx,
                                                       const char* owner) {
    auto* record = new (std::nothrow) JsPromiseRecord();
    if (!record) return 0;
    record->owner_vm = owner_vm;
    record->call_fn = call_fn;
    record->call_ctx = call_ctx;
    std::lock_guard<std::mutex> const guard(promise_lock());
    VjJsPromiseHandle handle = g_next_handle++;
    if (handle == 0) handle = g_next_handle++;
    promises().emplace(handle, record);
    trace_promise_ref_event("create_state", handle, record->refs, owner);
    return handle;
}



VjJsPromiseObject* js_promise_wrap_handle_impl(int64_t handle) {
    if (handle <= 0) return nullptr;
    auto* obj = static_cast<VjJsPromiseObject*>(vj_heap_calloc(1, sizeof(VjJsPromiseObject)));
    if (!obj) return nullptr;
    obj->obj.type = VJ_OBJ_JS_PROMISE;
    obj->handle = handle;
    vj_gc_register_allocated_object(&obj->obj, sizeof(VjJsPromiseObject));
    return obj;
}

uint64_t js_promise_box_handle_impl(VjJsPromiseHandle handle) {
    if (handle <= 0) return vj_value_null().bits;
    VjJsPromiseObject* obj = js_promise_wrap_handle_impl(handle);
    if (!obj) return vj_value_null().bits;
    return vj_value_obj(&obj->obj).bits;
}

VjJsPromiseHandle js_promise_unbox_value_bits_impl(uint64_t value_bits) {
    return promise_handle_from_value_bits(value_bits);
}

bool js_promise_resolve_impl(VjJsPromiseHandle handle, uint64_t value_bits) {
    std::vector<SettleSubscriber> subs;
    JsPromiseRecord* deferred_destroy = nullptr;
    VjJsPromiseState settled = VJ_JS_PROMISE_PENDING;
    uint64_t settled_bits = 0;
    bool did_settle = false;
    bool waiting_on_thenable = false;
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        JsPromiseRecord* target = get_locked(handle);
        if (!target || target->state != VJ_JS_PROMISE_PENDING) return false;

        // Thenable assimilation for Promise objects: adopt another's fate.
        VjJsPromiseHandle const other_handle = promise_handle_from_value_bits(value_bits);
        if (other_handle != 0 && other_handle != handle) {
            JsPromiseRecord* other = get_locked(other_handle);
            if (other) {
                if (other->state != VJ_JS_PROMISE_PENDING) {
                    settled = other->state;
                    settled_bits = other->result_bits;
                    did_settle = settle_locked(target, settled, settled_bits, subs,
                                               &deferred_destroy);
                } else {
                    JsReaction reaction{};
                    reaction.derived = handle;
                    retain_locked(handle, "pending-reaction-list");
                    other->reactions.push_back(reaction);
                    waiting_on_thenable = true;
                }
            }
        }

        if (!did_settle && !waiting_on_thenable) {
            settled = VJ_JS_PROMISE_FULFILLED;
            settled_bits = value_bits;
            did_settle = settle_locked(target, settled, settled_bits, subs,
                                       &deferred_destroy);
        }
    }
    destroy_deferred_records(deferred_destroy);
    if (waiting_on_thenable) return true;
    if (did_settle) {
        notify_settle_subs(subs, settled == VJ_JS_PROMISE_FULFILLED, settled_bits);
    }
    return did_settle;
}

bool js_promise_reject_impl(VjJsPromiseHandle handle, uint64_t reason_bits) {
    std::vector<SettleSubscriber> subs;
    JsPromiseRecord* deferred_destroy = nullptr;
    bool did_settle = false;
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        did_settle =
            settle_locked(get_locked(handle), VJ_JS_PROMISE_REJECTED, reason_bits, subs,
                          &deferred_destroy);
    }
    destroy_deferred_records(deferred_destroy);
    if (did_settle) {
        notify_settle_subs(subs, false, reason_bits);
    }
    return did_settle;
}

VjJsPromiseHandle js_promise_then_impl(VjJsPromiseHandle parent, uint64_t on_fulfilled_bits,
                                     uint64_t on_rejected_bits) {
    VjVM* owner_vm = vj_vm_current();
    VjJsPromiseCallFn* call_fn = g_call_fn;
    void* call_ctx = g_call_ctx;
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        JsPromiseRecord* parent_record = get_locked(parent);
        if (parent_record) {
            owner_vm = parent_record->owner_vm;
            call_fn = parent_record->call_fn;
            call_ctx = parent_record->call_ctx;
        }
    }
    VjJsPromiseHandle const derived =
        js_promise_create_owned_impl(owner_vm, call_fn, call_ctx, "then-derived");
    if (!derived) return 0;
    std::vector<SettleSubscriber> subs;
    JsPromiseRecord* deferred_destroy = nullptr;
    bool rejected_invalid = false;
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        JsPromiseRecord* record = get_locked(parent);
        if (!record) {
            rejected_invalid =
                settle_locked(get_locked(derived), VJ_JS_PROMISE_REJECTED, 0, subs,
                              &deferred_destroy);
        } else {
            JsPromiseRecord* derived_record = get_locked(derived);
            if (derived_record) derived_record->response_sink = record->response_sink;
            JsReaction reaction{};
            reaction.on_fulfilled_bits = on_fulfilled_bits;
            reaction.on_rejected_bits = on_rejected_bits;
            reaction.derived = derived;
            attach_then_locked(record, reaction, &deferred_destroy);
        }
    }
    destroy_deferred_records(deferred_destroy);
    if (rejected_invalid) {
        notify_settle_subs(subs, false, 0);
    }
    return derived;
}

VjJsPromiseHandle js_promise_finally_impl(VjJsPromiseHandle parent, uint64_t on_finally_bits) {
    VjVM* owner_vm = vj_vm_current();
    VjJsPromiseCallFn* call_fn = g_call_fn;
    void* call_ctx = g_call_ctx;
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        JsPromiseRecord* parent_record = get_locked(parent);
        if (parent_record) {
            owner_vm = parent_record->owner_vm;
            call_fn = parent_record->call_fn;
            call_ctx = parent_record->call_ctx;
        }
    }
    VjJsPromiseHandle const derived =
        js_promise_create_owned_impl(owner_vm, call_fn, call_ctx, "finally-derived");
    if (!derived) return 0;
    std::vector<SettleSubscriber> subs;
    JsPromiseRecord* deferred_destroy = nullptr;
    bool rejected_invalid = false;
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        JsPromiseRecord* record = get_locked(parent);
        if (!record) {
            rejected_invalid =
                settle_locked(get_locked(derived), VJ_JS_PROMISE_REJECTED, 0, subs,
                              &deferred_destroy);
        } else {
            JsPromiseRecord* derived_record = get_locked(derived);
            if (derived_record) derived_record->response_sink = record->response_sink;
            JsReaction reaction{};
            reaction.is_finally = true;
            reaction.on_finally_bits = on_finally_bits;
            reaction.derived = derived;
            attach_then_locked(record, reaction, &deferred_destroy);
        }
    }
    destroy_deferred_records(deferred_destroy);
    if (rejected_invalid) {
        notify_settle_subs(subs, false, 0);
    }
    return derived;
}

VjJsPromiseState js_promise_state_impl(VjJsPromiseHandle handle) {
    std::lock_guard<std::mutex> const guard(promise_lock());
    JsPromiseRecord const* record = get_locked(handle);
    return record ? record->state : VJ_JS_PROMISE_PENDING;
}

uint64_t js_promise_result_bits_impl(VjJsPromiseHandle handle) {
    std::lock_guard<std::mutex> const guard(promise_lock());
    JsPromiseRecord const* record = get_locked(handle);
    if (!record || record->state == VJ_JS_PROMISE_PENDING) return 0;
    return record->result_bits;
}

bool js_promise_is_handle_impl(VjJsPromiseHandle handle) {
    std::lock_guard<std::mutex> const guard(promise_lock());
    return get_locked(handle) != nullptr;
}

bool js_promise_subscribe_settle_impl(VjJsPromiseHandle handle, VjJsPromiseSettleFn* fn,
                                    void* user_data) {
    if (!fn) return false;
    bool fulfilled = false;
    uint64_t bits = 0;
    bool already = false;
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        JsPromiseRecord* record = get_locked(handle);
        if (!record) return false;
        record->handled = true;
        if (record->state != VJ_JS_PROMISE_PENDING) {
            fulfilled = record->state == VJ_JS_PROMISE_FULFILLED;
            bits = record->result_bits;
            already = true;
        } else {
            retain_locked(handle, "pending-settle-subscriber");
            record->settle_subs.push_back(SettleSubscriber{fn, user_data, handle});
            if (::vj::runtime::runtime_diagnostic_config().native_async_trace_set) {
                std::fprintf(stderr, "[VJ_NATIVE_ASYNC] js_promise.subscribe handle=%llu pending=1 user=%p\\n",
                             static_cast<unsigned long long>(handle), user_data);
            }
            return true;
        }
    }
    if (::vj::runtime::runtime_diagnostic_config().native_async_trace_set) {
        std::fprintf(stderr, "[VJ_NATIVE_ASYNC] js_promise.subscribe handle=%llu pending=0 fulfilled=%d user=%p\\n",
                     static_cast<unsigned long long>(handle), fulfilled ? 1 : 0, user_data);
    }
    if (already) {
        fn(user_data, fulfilled, bits);
    }
    return true;
}

void js_promise_mark_handled_impl(VjJsPromiseHandle handle) {
    std::lock_guard<std::mutex> const guard(promise_lock());
    JsPromiseRecord* record = get_locked(handle);
    if (record) record->handled = true;
}

void js_promise_set_unhandled_rejection_handler_impl(uint64_t callable_bits) {
    std::lock_guard<std::mutex> const guard(promise_lock());
    VjVM* const owner_vm = vj_vm_current();
    if (owner_vm == nullptr) {
        g_unhandled_rejection_handler_bits = callable_bits;
    } else if (callable_bits == 0) {
        unhandled_rejection_handlers().erase(owner_vm);
    } else {
        unhandled_rejection_handlers()[owner_vm] = callable_bits;
    }
}

bool js_promise_flush_unhandled_rejections_impl(void) {
    struct Pending {
        VjJsPromiseHandle handle = 0;
        uint64_t bits = 0;
        VjJsPromiseCallFn* call_fn = nullptr;
        void* call_ctx = nullptr;
    };
    std::vector<Pending> pending;
    uint64_t handler = 0;
    VjVM* const owner_vm = vj_vm_current();
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        if (owner_vm == nullptr) {
            handler = g_unhandled_rejection_handler_bits;
        } else {
            auto handler_it = unhandled_rejection_handlers().find(owner_vm);
            handler = handler_it == unhandled_rejection_handlers().end()
                ? 0 : handler_it->second;
        }
        for (const auto& entry : promises()) {
            JsPromiseRecord* record = entry.second;
            if (!record || record->state != VJ_JS_PROMISE_REJECTED) continue;
            if (owner_vm != nullptr && record->owner_vm != owner_vm) continue;
            if (record->handled || record->unhandled_reported) continue;
            record->unhandled_reported = true;
            record->handled = true;
            pending.push_back(Pending{entry.first, record->result_bits,
                                      record->call_fn, record->call_ctx});
        }
    }
    if (pending.empty()) return false;

    if (handler != 0) {
        for (const Pending& item : pending) {
            uint64_t out = 0;
            uint64_t const arg = item.bits;
            (void)host_call(item.call_fn ? item.call_fn : g_call_fn,
                            item.call_ctx ? item.call_ctx : g_call_ctx,
                            handler, &arg, 1, &out);
        }
        // User hook installed: suppress fail-closed exit (hook may exit itself).
        return false;
    }

    for (const Pending& item : pending) {
        char reason[512];
        format_unhandled_reason(item.bits, reason, sizeof(reason));
        fprintf(stderr, "UnhandledPromiseRejection: %s\n", reason);
    }
    return true;
}

void js_promise_retain_impl(VjJsPromiseHandle handle, const char* owner) {
    std::lock_guard<std::mutex> const guard(promise_lock());
    retain_locked(handle, owner);
}

bool js_promise_bind_native_future_impl(VjJsPromiseHandle handle, VjFuture* future) {
    if (!future) return false;
    std::lock_guard<std::mutex> const guard(promise_lock());
    JsPromiseRecord* const record = get_locked(handle);
    if (!record || record->native_async_future) return false;
    vj::runtime::future_retain_impl(future);
    record->native_async_future = future;
    return true;
}

VjFuture* js_promise_lookup_native_future_impl(VjJsPromiseHandle handle) {
    std::lock_guard<std::mutex> const guard(promise_lock());
    JsPromiseRecord* const record = get_locked(handle);
    if (!record || !record->native_async_future) return nullptr;
    vj::runtime::future_retain_impl(record->native_async_future);
    return record->native_async_future;
}

void js_promise_unbind_native_future_impl(VjJsPromiseHandle handle) {
    VjFuture* future = nullptr;
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        JsPromiseRecord* const record = get_locked(handle);
        if (!record) return;
        future = record->native_async_future;
        record->native_async_future = nullptr;
    }
    if (future) vj::runtime::future_release_impl(future);
}

static void release_promise_result_ownership(JsPromiseRecord* record) {
    if (!record || !record->result_owned || !record->result_ownership.release_value) return;
    record->result_ownership.release_value(record->result_bits,
                                           record->result_ownership.user_data);
    record->result_owned = false;
    record->result_ownership = {};
}

void js_promise_release_impl(VjJsPromiseHandle handle, const char* owner) {
    JsPromiseRecord* deferred_destroy = nullptr;
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        release_ref_locked(handle, owner, &deferred_destroy);
    }
    destroy_deferred_records(deferred_destroy);
}

void js_promise_for_each_root_impl(JsPromiseRootCallback* fn, void* ctx) {
    std::lock_guard<std::mutex> const guard(promise_lock());
    for_each_root_locked(nullptr, fn, ctx);
}

void js_promise_for_each_root_for_vm_impl(VjVM* owner_vm,
                                          JsPromiseRootCallback* fn, void* ctx) {
    std::lock_guard<std::mutex> const guard(promise_lock());
    for_each_root_locked(owner_vm, fn, ctx);
}

void js_promise_diagnostics_for_vm_impl(
    VjVM* owner_vm, JsPromiseDiagnosticSnapshot* out) {
    if (!out) return;
    *out = {};
    std::lock_guard<std::mutex> const guard(promise_lock());
    for (const auto& entry : promises()) {
        JsPromiseRecord const* const record = entry.second;
        if (!record || (owner_vm && record->owner_vm != owner_vm)) continue;
        ++out->records;
        const size_t refs = static_cast<size_t>(std::max(record->refs, 0));
        out->total_refs += refs;
        if (refs == 1) ++out->records_with_one_ref;
        else if (refs == 2) ++out->records_with_two_refs;
        else if (refs > 2) ++out->records_with_many_refs;
        if (!record->owner_vm) ++out->ownerless_records;
        out->reaction_count += record->reactions.size();
        out->settle_subscriber_count += record->settle_subs.size();
        out->native_future_count += record->native_async_future ? 1U : 0U;
        out->owned_result_count += record->result_owned ? 1U : 0U;
        switch (record->state) {
            case VJ_JS_PROMISE_PENDING: ++out->pending_records; break;
            case VJ_JS_PROMISE_FULFILLED: ++out->fulfilled_records; break;
            case VJ_JS_PROMISE_REJECTED: ++out->rejected_records; break;
        }
    }
    for (ReactionJob const* job : pending_reaction_jobs()) {
        if (job && (!owner_vm || job->owner_vm == owner_vm)) {
            ++out->pending_reaction_jobs;
        }
    }
}

void js_promise_reset_for_tests_impl(void) {
    std::unordered_map<VjJsPromiseHandle, JsPromiseRecord*> local;
    {
        std::lock_guard<std::mutex> const guard(promise_lock());
        local.swap(promises());
        g_next_handle = 1;
        g_unhandled_rejection_handler_bits = 0;
        unhandled_rejection_handlers().clear();
    }
    for (auto& entry : local) {
        if (entry.second->native_async_future) {
            vj::runtime::future_release_impl(entry.second->native_async_future);
            entry.second->native_async_future = nullptr;
        }
        release_promise_result_ownership(entry.second);
        delete entry.second;
    }
}

}  // namespace vj::runtime
