#ifndef VJ_CPP_SQLITE_POOL_HPP
#define VJ_CPP_SQLITE_POOL_HPP

#include "vj/sqlite_connection.hpp"
#include "vj/sqlite_cleanup_queue.hpp"
#include <algorithm>
#include <mutex>
#include <condition_variable>
#include <cstdio>
#include <cstdint>
#include <limits>

namespace vj::engine::cpp {
class SqlitePool final {
public:
    class WriterTicket;
    class ExecutionIntent;
    enum class Admission { Ordinary, Continuation };
private:
    // A parked zero-row autocommit read owns a frame, but no shared lock.
    // Exceptional exits remain hazards until the cleanup owner acknowledges them.
    enum class ReadState { Idle, Polling, PollingHandoff, ParkedWithoutLock, RetiringHazard };
    static bool polling(ReadState state) noexcept {
        return state == ReadState::Polling || state == ReadState::PollingHandoff;
    }
    static bool handoff(ReadState state) noexcept {
        return state == ReadState::PollingHandoff || state == ReadState::ParkedWithoutLock ||
            state == ReadState::RetiringHazard;
    }
    struct Slot {
        std::unique_ptr<SqliteConnection> connection;
        std::unique_ptr<SqliteConnection::Query> pending_query;
        ReadState read_state = ReadState::Idle;
        bool leased = false, rollback = false, cleaning = false, unopened = false;
        SqliteCleanupResult cleanup;
        std::uint64_t lease_generation = 0, retired_generation = 0;
    };
    struct State final : SqliteCleanupQueue::Record {
        std::mutex mutex;
        std::condition_variable retired;
        std::vector<Slot> slots;
        SqliteStorageConfig storage;
        SqliteEffectiveStorage initial_storage;
        SqliteCleanupQueue::Reservation retirement;
        bool opening = true, closing = false, closed = false, close_task_observer = false, outcome_acknowledged = false, outcome_transferred = false;
        int cleanup_error_code = 0;
        WriterTicket* writer_first = nullptr;
        WriterTicket* writer_last = nullptr;
        WriterTicket* writer_active = nullptr;
        WriterTicket* execution_writer = nullptr;
        bool execution_ready = false, rollback_conflicts = false;
        void request_shutdown() noexcept override {
            std::lock_guard lock(mutex); closing = true;
        }
        SqliteCleanupQueue::Result perform_cleanup() noexcept override {
            for (;;) {
                std::size_t selected = slots.size();
                SqliteConnection* connection = nullptr;
                std::unique_ptr<SqliteConnection::Query> pending_query;
                bool close = false;
                {
                    std::lock_guard lock(mutex);
                    if (opening) return SqliteCleanupQueue::Result::Retained;
                    for (std::size_t i = 0; i < slots.size(); ++i) {
                        auto& slot = slots[i];
                        if (!slot.connection || slot.leased || slot.cleaning ||
                            (!closing && !slot.rollback && !slot.pending_query)) continue;
                        selected = i; slot.cleaning = true;
                        pending_query = std::move(slot.pending_query);
                        connection = slot.connection.get(); close = closing; break;
                    }
                    if (!connection) {
                        bool live = false;
                        for (const auto& slot : slots) live |= bool(slot.connection) || slot.leased;
                        if (closing && !live) { closed = true; return SqliteCleanupQueue::Result::Retired; }
                        return SqliteCleanupQueue::Result::Retained;
                    }
                }
                // The selected connection cannot be acquired while cleaning.
                // All SQLite rollback/finalize/close calls execute on this worker.
                SqliteCleanupResult outcome;
                pending_query.reset();
                int code = outcome.rollback_code = connection->rollback_if_active_code();
                close |= code != 0;
                if (close) {
                    outcome.checkpoint = connection->passive_checkpoint();
                    const int checkpoint = outcome.checkpoint.code;
                    // Contention leaves a valid WAL pending; operational errors
                    // reject close, but never prevent native handle cleanup.
                    if (checkpoint && (checkpoint & 0xff) != 5 && !code) code = checkpoint;
                    int release = outcome.native_close_code = connection->close_code();
                    if (release && !code) code = release;
                    if (release) release = outcome.native_close_retry_code = connection->close_code();
                    if (release) {
                        std::fprintf(stderr,"SQLite cleanup could not release native handle: %d\n",release);
                        std::terminate();
                    }
                }
                std::unique_ptr<SqliteConnection> released;
                {
                    std::lock_guard lock(mutex);
                    auto& slot = slots[selected];
                    if (code && !cleanup_error_code) cleanup_error_code = code;
                    if (close) { slot.cleanup = outcome; released = std::move(slot.connection); }
                    slot.rollback = false; slot.cleaning = false;
                    slot.read_state = ReadState::Idle;
                    slot.retired_generation = slot.lease_generation;
                }
                retired.notify_all();
                // Its native handle is already closed; destruction performs no I/O.
            }
        }
        int unobserved_cleanup_error() noexcept override {
            std::lock_guard lock(mutex);
            if (close_task_observer || outcome_acknowledged || outcome_transferred || !cleanup_error_code) return 0;
            outcome_transferred = true; return cleanup_error_code;
        }
        ~State() override {
            for (const auto& slot : slots) if (slot.connection || slot.pending_query) std::terminate();
        }
    };
public:
    // Tickets wait without a connection or worker. The owner retains a granted
    // ticket until its native lease retirement is acknowledged.
    class WriterTicket final {
        friend class SqlitePool;
        friend class ExecutionIntent;
        std::shared_ptr<State> state_;
        WriterTicket* previous_ = nullptr;
        WriterTicket* next_ = nullptr;
        bool queued_ = false, granted_ = false, bound_ = false;
        std::size_t slot_ = 0;
        std::uint64_t generation_ = 0;
        explicit WriterTicket(std::shared_ptr<State> state) : state_(std::move(state)) {}
        void unlink() noexcept {
            if (!queued_) return;
            if (previous_) previous_->next_ = next_; else state_->writer_first = next_;
            if (next_) next_->previous_ = previous_; else state_->writer_last = previous_;
            previous_ = next_ = nullptr; queued_ = false;
        }
    public:
        WriterTicket(const WriterTicket&) = delete;
        WriterTicket& operator=(const WriterTicket&) = delete;
        bool observation_granted() const noexcept {
            std::lock_guard lock(state_->mutex);
            return granted_;
        }
        ~WriterTicket() {
            std::lock_guard lock(state_->mutex);
            unlink();
            if (state_->execution_writer == this) std::terminate();
            if (granted_) {
                if (state_->writer_active != this) std::terminate();
                if (bound_ && state_->slots[slot_].retired_generation < generation_)
                    std::terminate();
                state_->writer_active = nullptr;
            }
        }
    };
    // The intent must retire before its FIFO ticket. It owns no native handle.
    class ExecutionIntent final {
        friend class SqlitePool;
        std::shared_ptr<State> state_;
        WriterTicket* writer_;
        bool attached_ = false;
        ExecutionIntent(std::shared_ptr<State> state, WriterTicket& writer)
            : state_(std::move(state)), writer_(&writer) {}
    public:
        enum class Progress { Draining, Ready, Closed, Unusable };
        ExecutionIntent(const ExecutionIntent&) = delete;
        ExecutionIntent& operator=(const ExecutionIntent&) = delete;
        Progress poll() noexcept {
            std::lock_guard lock(state_->mutex);
            if (!attached_ || state_->execution_writer != writer_ || state_->writer_active != writer_)
                std::terminate();
            if (state_->closing) return Progress::Closed;
            // Until bound, the writer also needs one real connection. Old leases
            // must remain runnable while they own every slot, even without locks.
            if (!writer_->bound_) {
                bool available = false, live = false;
                for (const auto& slot : state_->slots) {
                    const bool owned = slot.leased || slot.rollback || slot.cleaning || slot.pending_query;
                    live |= owned;
                    available |= !owned && (slot.connection || slot.unopened) &&
                        slot.lease_generation != std::numeric_limits<std::uint64_t>::max();
                }
                if (!available) return live ? Progress::Draining : Progress::Unusable;
            }
            if (state_->rollback_conflicts) {
                for (std::size_t index = 0; index < state_->slots.size(); ++index) {
                    const auto& slot = state_->slots[index];
                    if (writer_->bound_ && writer_->slot_ == index &&
                        writer_->generation_ == slot.lease_generation) continue;
                    if (polling(slot.read_state) || slot.read_state == ReadState::RetiringHazard)
                        return Progress::Draining;
                }
            }
            state_->execution_ready = true;
            return Progress::Ready;
        }
        ~ExecutionIntent() {
            if (!attached_) return;
            std::lock_guard lock(state_->mutex);
            if (state_->execution_writer != writer_) std::terminate();
            state_->execution_writer = nullptr; state_->execution_ready = false;
        }
    };
    enum class OutcomeOwner { Registry, CloseTask };
    struct Status {
        bool closing;
        std::size_t leased;
        std::size_t available;
        std::optional<SqliteError> cleanup_error;
        bool closed;
        std::size_t cleanup_pending;
        bool writer_reserved = false;
        bool read_handoff_pending = false;
        bool writer_execution_pending = false;
        std::size_t executing_readers = 0, parked_readers = 0, retiring_readers = 0;
    };
    // A receipt identifies one lease, not the slot's current occupant. The worker
    // publishes retirement only after rollback or native close has completed.
    class RetirementReceipt final {
        friend class SqlitePool;
        std::shared_ptr<State> state_;
        std::size_t index_ = 0;
        std::uint64_t generation_ = 0;
        RetirementReceipt(std::shared_ptr<State> state, std::size_t index, std::uint64_t generation)
            : state_(std::move(state)), index_(index), generation_(generation) {}
    public:
        RetirementReceipt() = default;
        bool ready() const noexcept {
            if (!state_) return false;
            std::lock_guard lock(state_->mutex);
            return state_->slots[index_].retired_generation >= generation_;
        }
        // Shutdown-only wait after executor ownership has been relinquished.
        // The pool's cleanup queue may belong to a different live service.
        void wait() const {
            if(!state_)throw std::logic_error("SQLite retirement receipt is absent");
            std::unique_lock lock(state_->mutex);
            state_->retired.wait(lock,[&] {return state_->slots[index_].retired_generation>=generation_;});
        }
    };
    class Lease final {
        friend class SqlitePool;
        std::shared_ptr<State> state_;
        std::size_t index_;
        std::uint64_t generation_;
        bool active_ = false;
        std::unique_ptr<SqliteConnection::Query> query_;
        Lease(std::shared_ptr<State> state, std::size_t index, std::uint64_t generation)
            : state_(std::move(state)), index_(index), generation_(generation) {}
        SqliteConnection& connection() const noexcept { return *state_->slots[index_].connection; }
        struct Activity {
            Lease& lease;
            ~Activity() noexcept { lease.active_ = lease.connection().transaction_active(); }
        };
        class ReadPublication final {
            State& state_;
            std::size_t index_;
            bool admitted_ = false;
            ReadState final_ = ReadState::RetiringHazard;
        public:
            ReadPublication(Lease& lease, SqliteError& error, bool retained_frame = false)
                : state_(*lease.state_), index_(lease.index_) {
                std::lock_guard lock(state_.mutex);
                auto& slot = state_.slots[index_];
                if (polling(slot.read_state)) std::terminate();
                const auto* writer = state_.execution_writer;
                const bool own_writer = writer && writer->bound_ && writer->slot_ == index_ &&
                    writer->generation_ == lease.generation_;
                if (state_.rollback_conflicts && writer && state_.execution_ready && !own_writer) {
                    if (retained_frame) slot.read_state = ReadState::ParkedWithoutLock;
                    error = {5,"SQLite read waiting for writer execution"};
                    return;
                }
                slot.read_state = handoff(slot.read_state) ? ReadState::PollingHandoff : ReadState::Polling;
                admitted_ = true;
            }
            explicit operator bool() const noexcept { return admitted_; }
            void finish(SqliteConnection::Query::Progress progress) noexcept {
                final_ = progress == SqliteConnection::Query::Progress::Busy ? ReadState::ParkedWithoutLock : ReadState::Idle;
            }
            ~ReadPublication() {
                if (!admitted_) return;
                std::lock_guard lock(state_.mutex); state_.slots[index_].read_state = final_;
            }
        };
    public:
        struct ObservationIdentity {
            std::size_t slot;
            std::uint64_t generation;
        };
        Lease(const Lease&) = delete;
        Lease& operator=(const Lease&) = delete;
        // Only the lease owner can materialize its slot. The pool mutex is
        // held for publication, never for SQLite open or configuration.
        bool ensure_connection(SqliteError& error, bool* admission_wait = nullptr,
            const std::atomic<bool>* cancellation = nullptr) {
            auto& slot = state_->slots[index_];
            if (slot.connection) return true;
            if (!slot.unopened) {
                error = {21,"SQLite lease has no usable connection"};
                return false;
            }
            ReadPublication publication(*this, error);
            if (!publication) {
                if (admission_wait) *admission_wait = true;
                return false;
            }
            // No query frame survives a failed open.
            publication.finish(SqliteConnection::Query::Progress::Failed);
            auto opened = SqliteConnection::open(state_->initial_storage.filename, state_->storage, error, cancellation);
            if (!opened) return false;
            std::lock_guard lock(state_->mutex);
            slot.connection = std::move(opened);
            slot.unopened = false;
            return true;
        }

        // Detached immutable metadata; the enclosing pool/epoch supplies scope.
        // It is not an admission capability and performs no SQLite access.
        ObservationIdentity observation_identity() const noexcept {
            return {index_, generation_};
        }
        // One worker owns a lease at a time. Transaction state is sampled there,
        // so a later host-side destructor never needs to inspect SQLite.
        std::optional<SqliteRows> query(std::string_view sql,
            std::span<const SqliteValue> parameters, SqliteError& error) {
            if (!ensure_connection(error)) return {};
            Activity activity{*this}; ReadPublication publication(*this, error);
            if (!publication) return {};
            try {
                auto result = connection().query(sql, parameters, error);
                publication.finish(SqliteConnection::Query::Progress::Complete); return result;
            } catch (...) {
                // The synchronous connection API discards its native frame before unwinding.
                publication.finish(SqliteConnection::Query::Progress::Failed); throw;
            }
        }
        std::optional<SqliteRows> query_with_admission(std::string_view sql,
            std::span<const SqliteValue> parameters, SqliteError& error,
            bool writer_authorized, bool& needs_writer) {
            needs_writer = false;
            if (!ensure_connection(error)) return {};
            Activity activity{*this};
            ReadPublication publication(*this, error);
            if (!publication) return {};
            try {
                auto result = connection().query_with_admission(sql, parameters, error, writer_authorized, needs_writer);
                publication.finish(SqliteConnection::Query::Progress::Complete); return result;
            } catch (...) {
                publication.finish(SqliteConnection::Query::Progress::Failed); throw;
            }
        }
        SqliteConnection::CancellationScope cancellation_scope(const std::atomic<bool>* requested) {
            if (!requested) return {};
            SqliteError error;
            if (!ensure_connection(error, nullptr, requested)) throw std::runtime_error(error.message);
            return SqliteConnection::CancellationScope(connection(), requested);
        }
        bool has_query() const noexcept { return bool(query_); }
        int busy_timeout_milliseconds() const noexcept { return state_->storage.busy_timeout_milliseconds; }
        bool start_query(std::string_view sql, std::span<const SqliteValue> parameters,
            SqliteError& error, bool writer_authorized, bool& needs_writer, bool* admission_wait = nullptr) {
            needs_writer = false;
            if (admission_wait) *admission_wait = false;
            if (!ensure_connection(error, admission_wait)) return false;
            Activity activity{*this};
            if (query_) { error = {21,"SQLite lease already owns a query"}; return false; }
            ReadPublication publication(*this, error);
            if (!publication) {
                if (admission_wait) *admission_wait = true;
                return false;
            }
            try {
                query_ = connection().start_query(sql, parameters, error, writer_authorized, needs_writer);
                publication.finish(SqliteConnection::Query::Progress::Complete);
                return bool(query_);
            } catch (...) {
                publication.finish(SqliteConnection::Query::Progress::Failed); throw;
            }
        }
        SqliteConnection::Query::Progress poll_query(SqliteError& error, std::optional<SqliteRows>& rows) {
            rows.reset();
            if (!query_) { error = {21,"SQLite lease has no owned query"}; return SqliteConnection::Query::Progress::Failed; }
            Activity activity{*this};
            ReadPublication publication(*this, error, true);
            if (!publication) return SqliteConnection::Query::Progress::Busy;
            auto progress = query_->poll(SqliteConnection::Query::Wait::Yield, error);
            if (progress == SqliteConnection::Query::Progress::Complete) rows = query_->take_rows(error);
            if (progress != SqliteConnection::Query::Progress::Busy) query_.reset();
            publication.finish(progress);
            return progress;
        }
        std::optional<std::int64_t> execute(std::string_view sql,
            std::span<const SqliteValue> parameters, SqliteError& error) {
            if (!ensure_connection(error)) return {};
            Activity activity{*this}; return connection().execute(sql, parameters, error);
        }
        bool control(SqliteTransactionControl operation, SqliteError& error) {
            if (!ensure_connection(error)) return false;
            Activity activity{*this}; return connection().control(operation,error);
        }
        // Activity samples this on the worker after every native operation.
        bool observed_transaction_active() const noexcept { return active_; }
        bool transaction_active() {
            active_ = state_->slots[index_].connection && connection().transaction_active(); return active_;
        }
        // Return an owned snapshot that remains valid after the lease is released.
        // Configuration is immutable and this observation performs no SQLite I/O.
        SqliteEffectiveStorage effective_storage() const {
            return state_->slots[index_].connection ? connection().effective_storage() : state_->initial_storage;
        }
        RetirementReceipt retirement_receipt() const noexcept {
            return RetirementReceipt(state_, index_, generation_);
        }
        ~Lease() {
            std::lock_guard lock(state_->mutex);
            auto& slot = state_->slots[index_];
            if (polling(slot.read_state)) std::terminate();
            if (slot.pending_query) std::terminate();
            slot.pending_query = std::move(query_);
            slot.rollback = active_; slot.leased = false;
            if (!slot.rollback && !slot.pending_query && (!state_->closing || !slot.connection)) {
                slot.retired_generation = generation_;
                if (state_->closing) state_->retired.notify_all();
            }
            if ((slot.rollback || slot.pending_query || state_->closing) && !state_->retirement.request()) std::terminate();
        }
    };
    SqlitePool(const SqlitePool&) = delete;
    SqlitePool& operator=(const SqlitePool&) = delete;
    // Immutable lease provenance; observation numbers are not ownership tokens.
    bool owns_lease(const Lease& lease) const noexcept { return state_.get()==lease.state_.get(); }
    static std::unique_ptr<SqlitePool> open(std::string_view filename,
        std::size_t count, SqliteStorageConfig storage, SqliteCleanupQueue& cleanup, SqliteError& error) {
        error = {};
        if (count == 0 || count > 64 || (filename == ":memory:" && count != 1)) {
            error = {21, "Invalid SQLite pool size or private memory database multiplicity"}; return {};
        }
        auto state = std::make_shared<State>(); state->slots.resize(count);
        state->retirement = cleanup.reserve(state);
        if (!state->retirement) { error = {5,"SQLite cleanup reservation capacity exhausted"}; return {}; }
        struct Opening {
            std::shared_ptr<State> state;
            bool published = false;
            ~Opening() {
                std::lock_guard lock(state->mutex);
                state->opening = false;
                if (!published) state->closing = true;
                if (state->closing && !state->retirement.request()) std::terminate();
            }
        } opening{state};
        const auto initial_count = std::min(count, std::size_t{2});
        for (std::size_t i = 0; i < initial_count; ++i) {
            auto connection = SqliteConnection::open(filename, storage, error);
            if (!connection) return {};
            std::lock_guard lock(state->mutex); state->slots[i].connection = std::move(connection);
        }
        const auto effective = state->slots.front().connection->effective_storage();
        state->storage = storage;
        state->initial_storage = effective;
        for (std::size_t i = initial_count; i < count; ++i) state->slots[i].unopened = true;
        state->rollback_conflicts = effective.journal_mode == "delete" || effective.journal_mode == "persist";
        auto result = std::unique_ptr<SqlitePool>(new SqlitePool(state));
        if (!effective.ephemeral)
            result->observer_ = SqliteRevisionObserver::open(effective.filename);
        opening.published = true; return result;
    }
    std::unique_ptr<Lease> try_acquire(SqliteError& error, Admission admission = Admission::Ordinary) {
        error = {}; std::lock_guard lock(state_->mutex);
        if (state_->closing) { error = {21,"SQLite pool admission is closed"}; return {}; }
        if (state_->rollback_conflicts && state_->execution_writer) {
            error = {5,"SQLite read admission waiting for writer execution",SqliteFailurePhase::Unknown,true}; return {};
        }
        const bool reserve = writer_reservation_locked();
        // Continuations cannot bypass a writer reservation. Parked reads and
        // cleanup exclude their own slots; healthy slots remain usable by reads.
        if (admission == Admission::Continuation && reserve) {
            error = {5,"SQLite continuation waiting for ordinary pool admission",SqliteFailurePhase::Unknown,true}; return {};
        }
        if (reserve && (available_locked() <= 1 || read_handoff_pending_locked())) {
            error = {5,"SQLite connection reserved for queued writer",SqliteFailurePhase::Unknown,true}; return {};
        }
        return acquire_locked(error);
    }
    std::unique_ptr<WriterTicket> request_writer(SqliteError& error) {
        error = {};
        auto ticket = std::unique_ptr<WriterTicket>(new WriterTicket(state_));
        std::lock_guard lock(state_->mutex);
        if (state_->closing) { error = {21,"SQLite pool writer admission is closed"}; return {}; }
        ticket->previous_ = state_->writer_last;
        if (state_->writer_last) state_->writer_last->next_ = ticket.get();
        else state_->writer_first = ticket.get();
        state_->writer_last = ticket.get(); ticket->queued_ = true;
        return ticket;
    }
    std::unique_ptr<ExecutionIntent> request_execution_intent(WriterTicket& ticket, SqliteError& error) {
        error = {};
        auto intent = std::unique_ptr<ExecutionIntent>(new ExecutionIntent(state_, ticket));
        std::lock_guard lock(state_->mutex);
        if (ticket.state_.get() != state_.get()) {
            error = {21,"SQLite execution ticket belongs to another pool"}; return {};
        }
        if (state_->closing) { error = {21,"SQLite pool execution admission is closed"}; return {}; }
        if (state_->execution_writer) {
            error = state_->execution_writer == &ticket ? SqliteError{21,"SQLite writer already owns execution intent"} :
                SqliteError{5,"SQLite execution waiting for FIFO writer admission",SqliteFailurePhase::Unknown,true};
            return {};
        }
        if (!ticket.granted_) {
            if (state_->writer_active || state_->writer_first != &ticket) {
                error = {5,"SQLite execution waiting for FIFO writer admission",SqliteFailurePhase::Unknown,true}; return {};
            }
            ticket.unlink(); ticket.granted_ = true; state_->writer_active = &ticket;
        }
        if (state_->writer_active != &ticket) std::terminate();
        state_->execution_writer = &ticket; state_->execution_ready = false;
        intent->attached_ = true;
        return intent;
    }
    std::unique_ptr<Lease> try_acquire_writer(WriterTicket& ticket, SqliteError& error) {
        error = {}; std::lock_guard lock(state_->mutex);
        if (ticket.state_.get() != state_.get()) { error = {21,"SQLite writer ticket belongs to another pool"}; return {}; }
        if (state_->closing) { error = {21,"SQLite pool writer admission is closed"}; return {}; }
        if (ticket.bound_) { error = {21,"SQLite writer ticket already owns a lease"}; return {}; }
        if (!ticket.granted_) {
            if (state_->writer_active || state_->writer_first != &ticket) {
                error = {5,"SQLite writer waiting for FIFO admission",SqliteFailurePhase::Unknown,true}; return {};
            }
            ticket.unlink(); ticket.granted_ = true; state_->writer_active = &ticket;
        }
        if (state_->execution_writer == &ticket) {
            if (!state_->execution_ready) {
                error = {5,"SQLite writer execution is still draining",SqliteFailurePhase::Unknown,true}; return {};
            }
        } else if (read_handoff_pending_locked()) {
            error = {5,"SQLite writer waiting for parked read handoff",SqliteFailurePhase::Unknown,true}; return {};
        }
        auto lease = acquire_locked(error);
        if (lease) {
            ticket.bound_ = true; ticket.slot_ = lease->index_; ticket.generation_ = lease->generation_;
        }
        return lease;
    }
private:
    bool read_handoff_pending_locked() const noexcept {
        // An active read owns its slot; ordinary computation may overlap the
        // writer on another slot. Only a published BUSY/cleanup hazard prevents
        // a successive writer from bypassing the retained read frame.
        for (const auto& slot : state_->slots) if (handoff(slot.read_state)) return true;
        return false;
    }
    bool writer_reservation_locked() const noexcept {
        return state_->writer_active ? !state_->writer_active->bound_ : state_->writer_first != nullptr;
    }
    std::size_t available_locked() const noexcept {
        std::size_t count = 0;
        for (const auto& slot : state_->slots)
            count += !slot.leased && !slot.rollback && !slot.cleaning && !slot.pending_query && (slot.connection || slot.unopened) &&
                slot.lease_generation != std::numeric_limits<std::uint64_t>::max();
        return count;
    }
    std::unique_ptr<Lease> acquire_locked(SqliteError& error) {
        for (std::size_t i = 0; i < state_->slots.size(); ++i) {
            auto& slot = state_->slots[i];
            if (!slot.leased && !slot.rollback && !slot.cleaning && !slot.pending_query && (slot.connection || slot.unopened) &&
                slot.lease_generation != std::numeric_limits<std::uint64_t>::max()) {
                auto lease = std::unique_ptr<Lease>(new Lease(state_, i, slot.lease_generation + 1));
                ++slot.lease_generation; slot.leased = true; return lease;
            }
        }
        for (const auto& slot : state_->slots) {
            if (slot.leased || slot.rollback || slot.cleaning || slot.pending_query) {
                error = {5,"SQLite pool has no available connection",SqliteFailurePhase::Unknown,true}; return {};
            }
        }
        // No native owner can make progress: distinguish exhausted/failed slots
        // from temporary contention so accepted Tasks cannot wait indefinitely.
        error = {21,"SQLite pool has no usable connection"}; return {};
    }
public:
    void begin_close(OutcomeOwner outcome_owner) noexcept {
        bool request;
        {
            std::lock_guard lock(state_->mutex);
            state_->closing = true;
            state_->close_task_observer |= outcome_owner == OutcomeOwner::CloseTask;
            request = !state_->closed;
        }
        if (request) (void)state_->retirement.request();
    }
    Status status() const {
        std::lock_guard lock(state_->mutex);
        Status result{state_->closing,0,0,std::nullopt,state_->closed,0};
        result.writer_reserved = writer_reservation_locked();
        result.read_handoff_pending = read_handoff_pending_locked();
        result.writer_execution_pending = state_->rollback_conflicts && state_->execution_writer;
        if (state_->cleanup_error_code)
            result.cleanup_error = SqliteError{state_->cleanup_error_code,"SQLite pool connection cleanup failed"};
        for (const auto& slot : state_->slots) {
            result.executing_readers += polling(slot.read_state);
            result.parked_readers += slot.read_state == ReadState::ParkedWithoutLock;
            result.retiring_readers += slot.read_state == ReadState::RetiringHazard;
            if (slot.leased) ++result.leased;
            else if (slot.rollback || slot.cleaning || slot.pending_query) ++result.cleanup_pending;
            else if ((slot.connection || slot.unopened) && !state_->closing &&
                slot.lease_generation != std::numeric_limits<std::uint64_t>::max()) ++result.available;
        }
        return result;
    }
    // The database capability's execution owner is the only reader.
    std::optional<std::int64_t> observe_revision() noexcept {
        return observer_ ? observer_->read() : std::nullopt;
    }
    // Snapshot only on demand; ordinary admission/status needs no extra allocation.
    std::vector<SqliteEffectiveStorage> effective_storage() const {
        std::lock_guard lock(state_->mutex);
        std::vector<SqliteEffectiveStorage> result;
        result.reserve(state_->slots.size());
        for (const auto& slot : state_->slots)
            if (slot.connection) result.push_back(slot.connection->effective_storage());
        return result;
    }
    // Closed slots retain cleanup metadata; this observation performs no I/O.
    std::vector<SqliteCleanupResult> cleanup_results() const {
        std::lock_guard lock(state_->mutex);
        std::vector<SqliteCleanupResult> result;
        result.reserve(state_->slots.size());
        for (const auto& slot : state_->slots) result.push_back(slot.cleanup);
        return result;
    }
    void acknowledge_cleanup_outcome() noexcept {
        std::lock_guard lock(state_->mutex);
        if (!state_->closed) std::terminate();
        state_->outcome_acknowledged = true;
    }
    void abandon_close_observer() noexcept {
        int error = 0;
        {
            std::lock_guard lock(state_->mutex);
            state_->close_task_observer = false;
            if (state_->closed && !state_->outcome_acknowledged && !state_->outcome_transferred && state_->cleanup_error_code) {
                state_->outcome_transferred = true; error = state_->cleanup_error_code;
            }
        }
        state_->retirement.report_unobserved(error);
    }
    ~SqlitePool() { abandon_close_observer(); begin_close(OutcomeOwner::Registry); }
private:
    std::unique_ptr<SqliteRevisionObserver> observer_;
    explicit SqlitePool(std::shared_ptr<State> state) : state_(std::move(state)) {}
    std::shared_ptr<State> state_;
};
} // namespace vj::engine::cpp
#endif
