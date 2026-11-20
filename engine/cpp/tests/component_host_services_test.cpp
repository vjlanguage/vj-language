#include "vj/component_bcrypt_service.hpp"
#include "vj/component_filesystem_service.hpp"
#include "vj/component_heap.hpp"
#include "support/require.hpp"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <new>
#include <string_view>
#if defined(__unix__) || defined(__APPLE__)
#include <sys/ioctl.h>
#endif

// Instrument C++ allocations without replacing either native backend.
static thread_local bool monitor_worker = false;
static thread_local bool reject_worker_allocation = false;
static thread_local unsigned worker_allocations = 0;
static thread_local long owner_fail_after = -1;
void* operator new(std::size_t size) {
    if (monitor_worker) {
        ++worker_allocations;
        if (reject_worker_allocation) throw std::bad_alloc();
    }
    if (owner_fail_after == 0) throw std::bad_alloc();
    if (owner_fail_after > 0) --owner_fail_after;
    if (void* value = std::malloc(size ? size : 1)) return value;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* value) noexcept { std::free(value); }
void operator delete[](void* value) noexcept { std::free(value); }
void operator delete(void* value, std::size_t) noexcept { std::free(value); }
void operator delete[](void* value, std::size_t) noexcept { std::free(value); }

using namespace vj::engine::cpp;
using Clock = std::chrono::steady_clock;
static void until(auto predicate) {
    const auto deadline = Clock::now() + std::chrono::seconds(20);
    while (!predicate()) {
        VJ_TEST_REQUIRE(Clock::now() < deadline);
        std::this_thread::yield();
    }
}

// Only the first completion is held. Publishing has released the inbox mutex;
// this wake allocates nothing, runs no managed code and never reenters it.
struct Gate final : NativeCompletionWake {
    std::atomic<unsigned> notifications{0};
    std::atomic<bool> parked{false}, release{false};
    unsigned allocations[16]{};
    const bool fail_allocations;
    explicit Gate(bool fail = false) : fail_allocations(fail) {}
    void notify() noexcept override {
        const auto index = notifications.load(std::memory_order_relaxed);
        VJ_TEST_REQUIRE(index < 16);
        allocations[index] = worker_allocations;
        notifications.store(index + 1, std::memory_order_release);
        if (!index) {
            monitor_worker = true;
            reject_worker_allocation = fail_allocations;
            worker_allocations = 0;
            parked.store(true, std::memory_order_release);
            until([&] { return release.load(std::memory_order_acquire); });
        }
    }
};

struct Domain {
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    static bool validate(void* context, const CheckedValueLayouts& shapes,
                         std::uint32_t shape, VjValue value, std::string& error) {
        auto& self = *static_cast<Domain*>(context);
        if (self.heap->shapes().get() != &shapes) { error = "foreign shape"; return false; }
        return shapes.graph().nodes()[shape].kind == IR_TYPE_TASK
            ? self.tasks->validate(shape, value, error) : self.heap->validate(shape, value, error);
    }
};
struct Fixture {
    std::string error;
    std::shared_ptr<const CheckedValueLayouts> shapes;
    std::shared_ptr<Domain> domain;
    std::shared_ptr<const ComponentReferenceOwner> refs;
    std::shared_ptr<ConstructionRoots> roots;
    std::uint32_t task_word;
    Fixture() {
        CheckedTypeNode boolean; boolean.kind = IR_TYPE_I1;
        CheckedTypeNode task; task.kind = IR_TYPE_TASK; task.children = {0};
        auto graph = CheckedTypeGraph::admit_owned({boolean, task}, {1}, error);
        VJ_TEST_REQUIRE(graph);
        auto layout = CheckedValueLayouts::build(std::move(*graph), 1024, error);
        VJ_TEST_REQUIRE(layout);
        shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layout));
        task_word = *shapes->graph().identity(1);
        domain = std::make_shared<Domain>(Domain{std::make_shared<ComponentHeap>(shapes, 128, 1024),
            ComponentTaskStore::create(shapes, 128, error)});
        refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
            domain->heap->arena_id(), domain->tasks->arena_id(), domain, Domain::validate});
        VJ_TEST_REQUIRE(domain->heap->bind_references(refs, error));
        VJ_TEST_REQUIRE(domain->tasks->bind_references(refs, error));
        roots = std::make_shared<ConstructionRoots>(refs);
    }
    void state(VjValue task, ComponentTaskStore::State expected) {
        VJ_TEST_REQUIRE(domain->tasks->state(task, error) == expected);
    }
    void result(VjValue task, bool expected) {
        state(task, ComponentTaskStore::State::Fulfilled);
        VJ_TEST_REQUIRE(domain->tasks->borrow_result(task, [&](auto words, auto&) {
            return words.size() == 1 && words[0] == static_cast<std::uint64_t>(expected);
        }, error));
    }
    void finish(auto& service) {
        until([&] { VJ_TEST_REQUIRE(service.drain(error)); return service.pending(error) == false; });
    }
};

static void bcrypt_queue(bool fail_allocations) {
    Fixture f;
    const std::string password(48, 'p');
    std::array<char, BCRYPT_HASHSIZE> hash{};
    VJ_TEST_REQUIRE(bcrypt_hashpw(password.c_str(), "$2b$04$......................", hash.data()) == 0);
    auto service = ComponentBcryptService::create(f.shapes, f.refs, f.roots,
        f.domain->tasks, f.task_word, f.error, 1, 4);
    VJ_TEST_REQUIRE(service);
    auto gate = std::make_shared<Gate>(fail_allocations);
    VJ_TEST_REQUIRE(service->set_wakeup(gate, f.error));
    const auto first = service->submit(password, hash.data(), f.error); VJ_TEST_REQUIRE(first);
    until([&] { return gate->parked.load(std::memory_order_acquire); });
    VJ_TEST_REQUIRE(service->drain(f.error)); f.result(*first, true);
    const auto scope = f.domain->tasks->execution_scope(f.error); VJ_TEST_REQUIRE(scope);
    std::optional<VjValue> cancelled1, cancelled2;
    {
        ComponentTaskStore::ScopeLease active(*f.domain->tasks, scope);
        cancelled1 = service->submit(password, hash.data(), f.error);
        cancelled2 = service->submit(password, hash.data(), f.error);
    }
    VJ_TEST_REQUIRE(cancelled1 && cancelled2);
    const auto independent = service->submit(password, hash.data(), f.error); VJ_TEST_REQUIRE(independent);
    VJ_TEST_REQUIRE(f.domain->tasks->cancel_execution(scope, f.error));
    VJ_TEST_REQUIRE(service->drain(f.error));
    f.state(*cancelled1, ComponentTaskStore::State::Pending);
    f.state(*cancelled2, ComponentTaskStore::State::Pending);
    gate->release.store(true, std::memory_order_release);
    f.finish(*service);
    f.state(*cancelled1, ComponentTaskStore::State::Cancelled);
    f.state(*cancelled2, ComponentTaskStore::State::Cancelled);
    f.result(*independent, true);
    VJ_TEST_REQUIRE(service->close(f.error) && service->close(f.error));
    VJ_TEST_REQUIRE(service->pending(f.error) == false);
    VJ_TEST_REQUIRE(!service->submit(password, hash.data(), f.error));
    VJ_TEST_REQUIRE(gate->notifications.load(std::memory_order_acquire) == 4);
    std::printf("bcrypt queued cancellation: worker allocations after gate = %u\n", gate->allocations[3]);
    // Separate debugger evidence must establish the native-entry count.
    VJ_TEST_REQUIRE(gate->allocations[1] == 0 && gate->allocations[2] == 0 && gate->allocations[3] == 0);
}

static void bcrypt_values() {
    Fixture f;
    auto service = ComponentBcryptService::create(f.shapes, f.refs, f.roots,
        f.domain->tasks, f.task_word, f.error, 1, 2); VJ_TEST_REQUIRE(service);
    const std::string password(72, 'x');
    std::array<char, BCRYPT_HASHSIZE> hash{};
    VJ_TEST_REQUIRE(bcrypt_hashpw(password.c_str(), "$2b$04$......................", hash.data()) == 0);
    for (const auto& [input, expected] : {std::pair{password, true}, {std::string("mismatch"), false}}) {
        auto task = service->submit(input, hash.data(), f.error); VJ_TEST_REQUIRE(task);
        f.finish(*service); f.result(*task, expected);
    }
    for (auto invalid : {std::string{}, std::string("short"), std::string(61, 'x'),
                        std::string(60, 'x'), std::string("$2b$03$") + std::string(53, '.'),
                        std::string("$2b$17$") + std::string(53, '.'),
                        std::string("$2b$04$") + std::string(52, '.') + "!"}) {
        auto task = service->submit(password, invalid, f.error); VJ_TEST_REQUIRE(task);
        f.finish(*service); f.result(*task, false);
    }
    VJ_TEST_REQUIRE(!service->submit(std::string(73, 'x'), hash.data(), f.error));
    VJ_TEST_REQUIRE(!service->submit(std::string("a\0b", 3), hash.data(), f.error));
    // Job and detached-string admission failures precede Task publication.
    for (long allocation = 0; allocation < 3; ++allocation) {
        bool failed = false;
        owner_fail_after = allocation;
        try { (void)service->submit(password, hash.data(), f.error); }
        catch (const std::bad_alloc&) { failed = true; }
        owner_fail_after = -1;
        VJ_TEST_REQUIRE(failed && service->pending(f.error) == false);
    }
    auto reused = service->submit(password, hash.data(), f.error); VJ_TEST_REQUIRE(reused);
    f.finish(*service); f.result(*reused, true);
    VJ_TEST_REQUIRE(service->close(f.error));
}

static void filesystem_queue() {
    Fixture f;
    const auto folder = std::filesystem::temp_directory_path() /
        ("vj-host-services-" + std::to_string(Clock::now().time_since_epoch().count()));
    VJ_TEST_REQUIRE(std::filesystem::create_directory(folder));
    auto service = ComponentFilesystemService::create(f.shapes, f.refs, f.roots,
        f.domain->tasks, f.task_word, f.error, 1, 2, 4096); VJ_TEST_REQUIRE(service);
    auto gate = std::make_shared<Gate>(); VJ_TEST_REQUIRE(service->set_wakeup(gate, f.error));
    auto first = service->submit(VJCompilerHostIdentity::FsExistsAsync, folder.string(), {}, f.error);
    VJ_TEST_REQUIRE(first); until([&] { return gate->parked.load(std::memory_order_acquire); });
    VJ_TEST_REQUIRE(service->drain(f.error)); f.result(*first, true);
    const auto scope = f.domain->tasks->execution_scope(f.error); VJ_TEST_REQUIRE(scope);
    const auto cancelled_path = folder / "cancelled", independent_path = folder / "independent";
    std::optional<VjValue> cancelled;
    std::vector<std::uint8_t> input{'o', 'w', 'n', 'e', 'd'};
    {
        ComponentTaskStore::ScopeLease active(*f.domain->tasks, scope);
        cancelled = service->submit(VJCompilerHostIdentity::FsWriteBytesAsync,
            cancelled_path.string(), input, f.error);
    }
    auto independent = service->submit(VJCompilerHostIdentity::FsWriteBytesNewAsync,
        independent_path.string(), input, f.error); VJ_TEST_REQUIRE(cancelled && independent);
    input.assign(input.size(), 'z');
    VJ_TEST_REQUIRE(!service->submit(VJCompilerHostIdentity::FsExistsAsync, folder.string(), {}, f.error));
    VJ_TEST_REQUIRE(f.domain->tasks->cancel_execution(scope, f.error));
    VJ_TEST_REQUIRE(service->drain(f.error));
    f.state(*cancelled, ComponentTaskStore::State::Pending);
    VJ_TEST_REQUIRE(!std::filesystem::exists(cancelled_path));
    // The gate deliberately parks the first worker inside the wake callback.
    // Release it before submitting the next owned operation; a single-worker
    // service cannot make progress while an external wake callback is parked.
    gate->release.store(true, std::memory_order_release);
    f.finish(*service);
    const auto owned_scope = f.domain->tasks->execution_scope(f.error); VJ_TEST_REQUIRE(owned_scope);
    const auto owned_path = folder / "owned-new";
    std::optional<VjValue> owned_task;
    {
        ComponentTaskStore::ScopeLease active(*f.domain->tasks, owned_scope);
        owned_task = service->submit(VJCompilerHostIdentity::FsWriteBytesNewAsync,
            owned_path.string(), std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>("owned"), 5), f.error);
    }
    VJ_TEST_REQUIRE(owned_task);
    f.finish(*service);
    f.state(*owned_task, ComponentTaskStore::State::Fulfilled);
    VJ_TEST_REQUIRE(std::filesystem::exists(owned_path));
    VJ_TEST_REQUIRE(f.domain->tasks->cancel_execution(owned_scope, f.error));
    VJ_TEST_REQUIRE(service->cancel_scope(owned_scope, f.error));
    VJ_TEST_REQUIRE(!std::filesystem::exists(owned_path));
    const auto committed_scope = f.domain->tasks->execution_scope(f.error); VJ_TEST_REQUIRE(committed_scope);
    const auto committed_path = folder / "committed-new";
    std::optional<VjValue> committed_task;
    {
        ComponentTaskStore::ScopeLease active(*f.domain->tasks, committed_scope);
        committed_task = service->submit(VJCompilerHostIdentity::FsWriteBytesNewAsync,
            committed_path.string(), std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>("committed"), 9), f.error);
    }
    VJ_TEST_REQUIRE(committed_task); f.finish(*service);
    f.state(*committed_task, ComponentTaskStore::State::Fulfilled);
    std::optional<VjValue> commit_task;
    {
        ComponentTaskStore::ScopeLease active(*f.domain->tasks, committed_scope);
        commit_task = service->submit(VJCompilerHostIdentity::FsCommitFileAsync,
            committed_path.string(), {}, f.error);
    }
    VJ_TEST_REQUIRE(commit_task); f.finish(*service);
    f.state(*commit_task, ComponentTaskStore::State::Fulfilled);
    VJ_TEST_REQUIRE(f.domain->tasks->cancel_execution(committed_scope, f.error));
    VJ_TEST_REQUIRE(service->cancel_scope(committed_scope, f.error));
    VJ_TEST_REQUIRE(std::filesystem::exists(committed_path));
    f.state(*cancelled, ComponentTaskStore::State::Cancelled); f.result(*independent, true);
    VJ_TEST_REQUIRE(!std::filesystem::exists(cancelled_path));
    std::ifstream file(independent_path, std::ios::binary);
    const std::string contents{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    VJ_TEST_REQUIRE(contents == "owned"); file.close();
    auto reused = service->submit(VJCompilerHostIdentity::FsRemoveFileAsync,
        independent_path.string(), {}, f.error); VJ_TEST_REQUIRE(reused);
    f.finish(*service); f.result(*reused, true);
    VJ_TEST_REQUIRE(service->close(f.error) && service->close(f.error));
    VJ_TEST_REQUIRE(service->pending(f.error) == false);
    VJ_TEST_REQUIRE(!service->submit(VJCompilerHostIdentity::FsExistsAsync, folder.string(), {}, f.error));
    VJ_TEST_REQUIRE(!std::filesystem::exists(independent_path));
    VJ_TEST_REQUIRE(std::filesystem::remove(committed_path));
    VJ_TEST_REQUIRE(std::filesystem::remove(folder));
}

// Only the integration fixture exports these atomic signals. The debugger
// never calls managed code or changes the production service implementation.
static std::atomic<bool> native_entered{false}, release_reader{false};
static std::atomic<unsigned> cancel_marker{0}, close_returned{0};
extern "C" [[gnu::used, gnu::noinline]] void vj_test_signal_native_entered() {
    native_entered.store(true, std::memory_order_release);
}
extern "C" [[gnu::used, gnu::noinline]] void vj_test_release_reader() {
    release_reader.store(true, std::memory_order_release);
}
extern "C" [[gnu::used, gnu::noinline]] void vj_test_cancel_observed() {
    cancel_marker.fetch_add(1, std::memory_order_release);
}
[[gnu::noinline]] static bool close_bcrypt(ComponentBcryptService& service, std::string& error) {
    const bool result = service.close(error);
    close_returned.store(1, std::memory_order_release);
    return result;
}
[[gnu::noinline]] static bool close_filesystem(ComponentFilesystemService& service, std::string& error) {
    const bool result = service.close(error);
    close_returned.store(1, std::memory_order_release);
    return result;
}

static void bcrypt_active(bool closing) {
    Fixture f;
    const std::string password(48, 'p');
    std::array<char, BCRYPT_HASHSIZE> hash{};
    VJ_TEST_REQUIRE(bcrypt_hashpw(password.c_str(), "$2b$04$......................", hash.data()) == 0);
    auto service = ComponentBcryptService::create(f.shapes, f.refs, f.roots,
        f.domain->tasks, f.task_word, f.error, 1, 2); VJ_TEST_REQUIRE(service);
    const auto scope = f.domain->tasks->execution_scope(f.error); VJ_TEST_REQUIRE(scope);
    std::optional<VjValue> entered;
    {
        ComponentTaskStore::ScopeLease active(*f.domain->tasks, scope);
        entered = service->submit(password, hash.data(), f.error);
    }
    auto independent = service->submit(password, hash.data(), f.error);
    VJ_TEST_REQUIRE(entered && independent);
    // LLDB stops the real BF_crypt worker and signals this barrier. Only the
    // execution owner may run until it reaches the marker or the close join.
    until([] { return native_entered.load(std::memory_order_acquire); });
    VJ_TEST_REQUIRE(f.domain->tasks->cancel_execution(scope, f.error));
    VJ_TEST_REQUIRE(service->drain(f.error));
    f.state(*entered, ComponentTaskStore::State::Pending);
    f.state(*independent, ComponentTaskStore::State::Pending);
    VJ_TEST_REQUIRE(service->pending(f.error) == true);
    if (closing) {
        VJ_TEST_REQUIRE(close_bcrypt(*service, f.error));
        VJ_TEST_REQUIRE(close_returned.load(std::memory_order_acquire) == 1);
        f.state(*independent, ComponentTaskStore::State::Cancelled);
        VJ_TEST_REQUIRE(!service->submit(password, hash.data(), f.error));
    } else {
        vj_test_cancel_observed();
        f.finish(*service);
        f.result(*independent, true);
        VJ_TEST_REQUIRE(service->close(f.error));
    }
    f.state(*entered, ComponentTaskStore::State::Cancelled);
    VJ_TEST_REQUIRE(service->pending(f.error) == false && service->close(f.error));
    std::printf("bcrypt active %s: pending while native held; terminal tasks and native join passed\n",
                closing ? "close" : "cancel");
}

static void filesystem_active(bool closing) {
#if defined(__unix__) || defined(__APPLE__)
    Fixture f;
    const auto folder = std::filesystem::temp_directory_path() /
        ("vj-active-fifo-" + std::to_string(Clock::now().time_since_epoch().count()));
    VJ_TEST_REQUIRE(std::filesystem::create_directory(folder));
    const auto fifo = folder / "stream", independent_path = folder / "independent", reused_path = folder / "reused";
    VJ_TEST_REQUIRE(::mkfifo(fifo.c_str(), 0600) == 0);
    const int reader = ::open(fifo.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    VJ_TEST_REQUIRE(reader >= 0);
    constexpr std::size_t payload_size = 4 * 1024 * 1024;
    std::vector<std::uint8_t> input(payload_size, 'Q');
    auto service = ComponentFilesystemService::create(f.shapes, f.refs, f.roots,
        f.domain->tasks, f.task_word, f.error, 1, 2, 8 * 1024 * 1024); VJ_TEST_REQUIRE(service);
    const auto scope = f.domain->tasks->execution_scope(f.error); VJ_TEST_REQUIRE(scope);
    std::optional<VjValue> entered;
    {
        ComponentTaskStore::ScopeLease active(*f.domain->tasks, scope);
        entered = service->submit(VJCompilerHostIdentity::FsWriteBytesAsync, fifo.string(), input, f.error);
    }
    VJ_TEST_REQUIRE(entered);
    std::uint8_t first = 0;
    until([&] {
        const auto count = ::read(reader, &first, 1);
        VJ_TEST_REQUIRE(count >= 0 || errno == EAGAIN || errno == EINTR);
        return count == 1;
    });
    int unread = 0;
    VJ_TEST_REQUIRE(first == 'Q' && ::ioctl(reader, FIONREAD, &unread) == 0 && unread >= 0);
    VJ_TEST_REQUIRE(static_cast<std::size_t>(unread) + 1 < payload_size);
    input.assign(input.size(), 'X');
    const std::uint8_t other[]{'o', 'w', 'n', 'e', 'd'};
    auto independent = service->submit(VJCompilerHostIdentity::FsWriteBytesNewAsync,
        independent_path.string(), other, f.error); VJ_TEST_REQUIRE(independent);
    VJ_TEST_REQUIRE(f.domain->tasks->cancel_execution(scope, f.error));
    VJ_TEST_REQUIRE(service->drain(f.error));
    f.state(*entered, ComponentTaskStore::State::Pending);
    f.state(*independent, ComponentTaskStore::State::Pending);
    std::atomic<bool> eof{false};
    std::size_t bytes = 1;
    std::thread drainer([&] {
        until([] { return release_reader.load(std::memory_order_acquire); });
        std::array<std::uint8_t, 65536> buffer{};
        const auto deadline = Clock::now() + std::chrono::seconds(20);
        for (;;) {
            VJ_TEST_REQUIRE(Clock::now() < deadline);
            const auto count = ::read(reader, buffer.data(), buffer.size());
            if (count == 0) break;
            if (count < 0) {
                VJ_TEST_REQUIRE(errno == EAGAIN || errno == EINTR);
                std::this_thread::yield(); continue;
            }
            VJ_TEST_REQUIRE(bytes + static_cast<std::size_t>(count) <= payload_size);
            for (ssize_t i = 0; i < count; ++i) VJ_TEST_REQUIRE(buffer[static_cast<std::size_t>(i)] == 'Q');
            bytes += static_cast<std::size_t>(count);
        }
        VJ_TEST_REQUIRE(bytes == payload_size);
        eof.store(true, std::memory_order_release);
    });
    if (closing) {
        // The debugger releases the reader only after observing this owner's
        // close join and the native worker blocked in the real FIFO write.
        VJ_TEST_REQUIRE(close_filesystem(*service, f.error));
        drainer.join();
        f.state(*independent, ComponentTaskStore::State::Cancelled);
        VJ_TEST_REQUIRE(!std::filesystem::exists(independent_path));
        VJ_TEST_REQUIRE(!service->submit(VJCompilerHostIdentity::FsExistsAsync, folder.string(), {}, f.error));
    } else {
        vj_test_release_reader();
        until([&] { return eof.load(std::memory_order_acquire); });
        drainer.join();
        f.state(*entered, ComponentTaskStore::State::Pending);
        f.finish(*service); f.result(*independent, true);
        std::ifstream file(independent_path, std::ios::binary);
        VJ_TEST_REQUIRE(std::string(std::istreambuf_iterator<char>(file), {}) == "owned"); file.close();
        // A second full input also proves native input budget/capacity reuse.
        auto reused = service->submit(VJCompilerHostIdentity::FsWriteBytesNewAsync,
            reused_path.string(), input, f.error); VJ_TEST_REQUIRE(reused);
        f.finish(*service); f.result(*reused, true);
        std::ifstream copied(reused_path, std::ios::binary);
        std::array<char, 65536> buffer{}; std::size_t size = 0;
        while (copied.read(buffer.data(), buffer.size()) || copied.gcount()) {
            for (std::streamsize i = 0; i < copied.gcount(); ++i) VJ_TEST_REQUIRE(buffer[static_cast<std::size_t>(i)] == 'X');
            size += static_cast<std::size_t>(copied.gcount());
        }
        VJ_TEST_REQUIRE(size == payload_size && copied.eof()); copied.close();
        VJ_TEST_REQUIRE(service->close(f.error));
        VJ_TEST_REQUIRE(std::filesystem::remove(independent_path) && std::filesystem::remove(reused_path));
    }
    VJ_TEST_REQUIRE(eof.load(std::memory_order_acquire) && bytes == payload_size);
    f.state(*entered, ComponentTaskStore::State::Cancelled);
    VJ_TEST_REQUIRE(service->pending(f.error) == false && service->close(f.error));
    VJ_TEST_REQUIRE(::close(reader) == 0);
    VJ_TEST_REQUIRE(std::filesystem::remove(fifo) && std::filesystem::remove(folder));
    std::printf("filesystem active %s: %zu bytes validated; writer EOF, terminal tasks and native join passed\n",
                closing ? "close" : "cancel", bytes);
#else
    (void)closing;
    VJ_TEST_REQUIRE(false); // No POSIX FIFO acceptance claim on other targets.
#endif
}

int main(int argc, char** argv) {
    const std::string_view mode = argc > 1 ? argv[1] : "all";
    if (mode == "all" || mode == "filesystem") filesystem_queue();
    if (mode == "all" || mode == "bcrypt-values") bcrypt_values();
    if (mode == "all" || mode == "bcrypt-queue") bcrypt_queue(false);
    if (mode == "all" || mode == "bcrypt-oom") bcrypt_queue(true);
#if defined(__unix__) || defined(__APPLE__)
    if (mode == "all" || mode == "filesystem-active-cancel") filesystem_active(false);
#else
    if (mode == "filesystem-active-cancel") filesystem_active(false);
#endif
    if (mode == "filesystem-active-close") filesystem_active(true);
    if (mode == "bcrypt-active-cancel") bcrypt_active(false);
    if (mode == "bcrypt-active-close") bcrypt_active(true);
    VJ_TEST_REQUIRE(mode == "all" || mode == "filesystem" || mode == "bcrypt-values" ||
                    mode == "bcrypt-queue" || mode == "bcrypt-oom" || mode == "filesystem-active-cancel" ||
                    mode == "filesystem-active-close" || mode == "bcrypt-active-cancel" || mode == "bcrypt-active-close");
    std::printf("host service control passed: %.*s\n", static_cast<int>(mode.size()), mode.data());
}
