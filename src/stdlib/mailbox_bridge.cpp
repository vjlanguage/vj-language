/**
 * @file mailbox_bridge.cpp
 * @brief std.mailbox backed by CAF actors when VJ_HAS_CAF is set.
 *
 * Phase A API shape is preserved. Phase B uses actor-framework submodule
 * sources (third_party/vendor/actor-framework) via libcaf_core — no Homebrew.
 */

#include "stdlib/mailbox_bridge.hpp"
#include "vj/mailbox_bridge_impl.hpp"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <unordered_map>

#ifdef VJ_HAS_CAF
#include "caf/actor_system.hpp"
#include "caf/actor_system_config.hpp"
#include "caf/actor.hpp"
#include "caf/anon_mail.hpp"
#include "caf/behavior.hpp"
#include "caf/event_based_actor.hpp"
#include "caf/exit_reason.hpp"
#include "caf/init_global_meta_objects.hpp"
#include "caf/send.hpp"
#endif

namespace {

#ifdef VJ_HAS_CAF

struct MailboxState {
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<int64_t> messages;
    bool closed = false;
    uint64_t send_seq = 0;
    uint64_t recv_seq = 0;
    caf::actor actor;
};

using MailboxStatePtr = std::shared_ptr<MailboxState>;

static std::mutex& mailbox_mutex() {
    static std::mutex mutex;
    return mutex;
}

static std::unordered_map<int64_t, MailboxStatePtr>& mailboxes() {
    static std::unordered_map<int64_t, MailboxStatePtr> records;
    return records;
}

int64_t g_next_handle = 1;

struct CafRuntime {
    caf::actor_system_config config;
    std::unique_ptr<caf::actor_system> system;
};

CafRuntime& caf_runtime() {
    // Intentionally leak the process-wide CAF system: destroying actor_system
    // during static teardown races with lingering actors and crashes on exit.
    static std::once_flag once;
    static CafRuntime* runtime = nullptr;
    std::call_once(once, []() {
        caf::core::init_global_meta_objects();
        runtime = new CafRuntime();
        runtime->system = std::make_unique<caf::actor_system>(runtime->config);
    });
    return *runtime;
}

caf::behavior mailbox_actor_behavior(caf::event_based_actor* actor, MailboxStatePtr const& state) {
    (void)actor;
    return {
        [state](int64_t message) {
            std::lock_guard<std::mutex> const lock(state->mutex);
            if (state->closed) {
                return;
            }
            state->messages.push_back(message);
            state->recv_seq += 1;
            state->cv.notify_all();
        },
    };
}

MailboxStatePtr find_locked(int64_t handle) {
    auto it = mailboxes().find(handle);
    return it == mailboxes().end() ? nullptr : it->second;
}

#else

struct MailboxRecord {
    int64_t handle = 0;
    bool closed = true;
    std::deque<int64_t> messages;
};

static std::mutex& mailbox_mutex() {
    static std::mutex mutex;
    return mutex;
}

static std::unordered_map<int64_t, MailboxRecord*>& mailboxes() {
    static std::unordered_map<int64_t, MailboxRecord*> records;
    return records;
}

int64_t g_next_handle = 1;

MailboxRecord* find_locked(int64_t handle) {
    auto it = mailboxes().find(handle);
    return it == mailboxes().end() ? nullptr : it->second;
}

MailboxRecord* live_locked(int64_t handle) {
    MailboxRecord* record = find_locked(handle);
    if (!record || record->closed) return nullptr;
    return record;
}

#endif

}  // namespace

#define vj_mailbox_create vj_mailbox_create_impl
#define vj_mailbox_send vj_mailbox_send_impl
#define vj_mailbox_try_receive vj_mailbox_try_receive_impl
#define vj_mailbox_try_receive_any vj_mailbox_try_receive_any_impl
#define vj_mailbox_close vj_mailbox_close_impl
#define vj_mailbox_is_mailbox vj_mailbox_is_mailbox_impl

namespace vj::stdlib {

int64_t vj_mailbox_create(void) {
#ifdef VJ_HAS_CAF
    auto state = std::make_shared<MailboxState>();
    if (!state) {
        return 0;
    }

    CafRuntime& runtime = caf_runtime();
    if (!runtime.system) {
        return 0;
    }
    state->actor = runtime.system->spawn(mailbox_actor_behavior, state);

    std::lock_guard<std::mutex> const lock(mailbox_mutex());
    int64_t handle = g_next_handle++;
    while (handle == 0 || mailboxes().contains(handle)) {
        handle = g_next_handle++;
    }
    mailboxes().emplace(handle, state);
    return handle;
#else
    auto* record = new (std::nothrow) MailboxRecord();
    if (!record) return 0;

    std::lock_guard<std::mutex> lock(mailbox_mutex());
    int64_t handle = g_next_handle++;
    while (handle == 0 || mailboxes().find(handle) != mailboxes().end()) {
        handle = g_next_handle++;
    }
    record->handle = handle;
    record->closed = false;
    mailboxes().emplace(handle, record);
    return handle;
#endif
}

bool vj_mailbox_send(int64_t handle, int64_t message) {
#ifdef VJ_HAS_CAF
    MailboxStatePtr state;
    uint64_t my_seq = 0;
    caf::actor actor;
    {
        std::lock_guard<std::mutex> const map_lock(mailbox_mutex());
        state = find_locked(handle);
        if (!state) {
            return false;
        }
        std::lock_guard<std::mutex> const lock(state->mutex);
        if (state->closed) {
            return false;
        }
        my_seq = ++state->send_seq;
        actor = state->actor;
    }

    caf::anon_mail(message).send(actor);

    std::unique_lock<std::mutex> lock(state->mutex); // NOLINT(clang-analyzer-unix.Malloc): CAF owns the queued message.
    const bool delivered = state->cv.wait_for(
        lock,
        std::chrono::seconds(5),
        [&]() { return state->closed || state->recv_seq >= my_seq; });
    return delivered && !state->closed;
#else
    std::lock_guard<std::mutex> lock(mailbox_mutex());
    MailboxRecord* record = live_locked(handle);
    if (!record) return false;
    record->messages.push_back(message);
    return true;
#endif
}

bool vj_mailbox_try_receive(int64_t handle, int64_t* out_message) {
#ifdef VJ_HAS_CAF
    MailboxStatePtr state;
    {
        std::lock_guard<std::mutex> const map_lock(mailbox_mutex());
        state = find_locked(handle);
    }
    if (!state) {
        return false;
    }
    std::lock_guard<std::mutex> const lock(state->mutex);
    if (state->closed || state->messages.empty()) {
        return false;
    }
    if (out_message) {
        *out_message = state->messages.front();
    }
    state->messages.pop_front();
    return true;
#else
    std::lock_guard<std::mutex> lock(mailbox_mutex());
    MailboxRecord* record = live_locked(handle);
    if (!record || record->messages.empty()) return false;
    if (out_message) *out_message = record->messages.front();
    record->messages.pop_front();
    return true;
#endif
}

int64_t vj_mailbox_try_receive_any(int64_t handle) {
    // Match include/vj/value.hpp NaN-boxing so native `any` equality works.
    static constexpr uint64_t qnan_bits = 0x7FF8000000000000ULL;
    static constexpr uint64_t tag_shift = 48;
    static constexpr uint64_t payload_mask = 0x0000FFFFFFFFFFFFULL;
    static constexpr uint64_t tag_null = 0;
    static constexpr uint64_t tag_int = 2;

    int64_t message = 0;
    if (!vj_mailbox_try_receive(handle, &message)) {
        return static_cast<int64_t>(qnan_bits | (tag_null << tag_shift));
    }
    uint64_t const payload = static_cast<uint64_t>(message) & payload_mask;
    return static_cast<int64_t>(qnan_bits | (tag_int << tag_shift) | payload);
}

bool vj_mailbox_close(int64_t handle) {
#ifdef VJ_HAS_CAF
    MailboxStatePtr state;
    caf::actor actor;
    {
        std::lock_guard<std::mutex> const map_lock(mailbox_mutex());
        auto it = mailboxes().find(handle);
        if (it == mailboxes().end() || !it->second) {
            return false;
        }
        state = it->second;
        {
            std::lock_guard<std::mutex> const lock(state->mutex);
            if (state->closed) {
                return false;
            }
            state->closed = true;
            state->messages.clear();
            actor = state->actor;
        }
        mailboxes().erase(it);
    }
    if (actor) {
        caf::anon_send_exit(actor, caf::exit_reason::user_shutdown);
    }
    return true;
#else
    MailboxRecord* record = nullptr;
    {
        std::lock_guard<std::mutex> lock(mailbox_mutex());
        auto it = mailboxes().find(handle);
        if (it == mailboxes().end() || !it->second || it->second->closed) {
            return false;
        }
        record = it->second;
        record->closed = true;
        record->messages.clear();
        mailboxes().erase(it);
    }
    delete record;
    return true;
#endif
}

bool vj_mailbox_is_mailbox(int64_t handle) {
#ifdef VJ_HAS_CAF
    std::lock_guard<std::mutex> const map_lock(mailbox_mutex());
    MailboxStatePtr const state = find_locked(handle);
    if (!state) {
        return false;
    }
    std::lock_guard<std::mutex> const lock(state->mutex);
    return !state->closed;
#else
    std::lock_guard<std::mutex> lock(mailbox_mutex());
    return live_locked(handle) != nullptr;
#endif
}

} // namespace vj::stdlib

#undef vj_mailbox_create
#undef vj_mailbox_send
#undef vj_mailbox_try_receive
#undef vj_mailbox_try_receive_any
#undef vj_mailbox_close
#undef vj_mailbox_is_mailbox
