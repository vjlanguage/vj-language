#pragma once
#include "vj/thread_identity.hpp"

#include "vj/checked_component_program.hpp"
#include "vj/value_construction.hpp"
#include "vj/value_store.hpp"
#include <atomic>
#include <cstring>
#include <unordered_map>

namespace vj::engine::cpp {

// Managed graph nodes, not unconditional roots. Shared cells contain full typed
// values; closures own immutable snapshots or internal cell references.
class ComponentEnvironmentStore final {
    friend class ComponentCollector;
public:
    struct PreparedCapture {
        bool shared = false;
        std::uint32_t target_local = 0;
        std::uint32_t type_word = 0;
        std::uint32_t words = 0;
        std::vector<std::uint64_t> snapshot;
        VjValue cell{};
    };
    struct PreparedClosure {
        VjValue closure{};
        std::uint32_t target = UINT32_MAX;
        std::uint32_t signature = 0;
        std::vector<PreparedCapture> captures;
    };
    static constexpr std::uint64_t closure_bit = std::uint64_t{1} << 63;
    struct Capture { std::unique_ptr<ComponentOwnedValue> value; VjValue cell{}; };
private:
    struct Cell {
        std::uint32_t type_word;
        std::vector<std::uint64_t> storage;
        bool initialized=false;
        Cell(std::uint32_t word,std::size_t width):type_word(word),storage(2*width){}
        std::span<const std::uint64_t> words()const noexcept{return std::span<const std::uint64_t>(storage).first(storage.size()/2);}
    };
    struct Slot { std::uint32_t generation = 1; std::unique_ptr<Cell> cell; };
    struct Closure {
        std::size_t site;
        std::vector<std::uint64_t> words;
        mutable bool collection_marked = false;
    };
    inline static std::atomic<std::uint64_t> next_closure_{1};
    ArenaIdentity cell_arena_;
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::weak_ptr<const ComponentReferenceOwner> references_;
    std::weak_ptr<ConstructionRoots> roots_;
    bool bound_ = false, busy_ = false;
    std::uint32_t limit_;
    std::uint64_t debt_ = 0;
    std::vector<Slot> cells_;
    std::vector<std::uint32_t> free_;
    std::unordered_map<std::uint64_t, std::unique_ptr<Closure>> closures_;
    std::vector<std::uint8_t> collection_cell_marked_;
    std::vector<std::uint64_t> traversal_;
    const std::thread::id thread_ = current_thread_id();
    struct Busy { bool& flag; explicit Busy(bool& value) : flag(value) { flag = true; } ~Busy() { flag = false; } };
    bool enter(std::string& error) const {
        if (thread_ != current_thread_id() || busy_) { error = "environment store requires its idle execution owner"; return false; }
        return true;
    }
    std::shared_ptr<ConstructionRoots> mutation(std::string& error) const {
        error.clear(); if (!enter(error)) return {};
        auto roots = roots_.lock();
        if (!roots || !roots->idle() || roots->references_.get() != references_.lock().get()) {
            error = "environment mutation requires its exact live idle root domain"; return {};
        }
        return roots;
    }
    Cell* resolve_cell(VjValue value, std::string& error) const {
        const auto index = static_cast<std::uint32_t>(value.payload);
        if (thread_ != current_thread_id() || value.tag != VJ_VALUE_HEAP_HANDLE ||
            value.auxiliary != cell_arena_.id() || !index || index > cells_.size()) {
            error = "internal cell has a foreign arena or slot"; return nullptr;
        }
        const auto& slot = cells_[index - 1];
        if (!slot.cell || slot.generation != static_cast<std::uint32_t>(value.payload >> 32)) {
            error = "internal cell is stale"; return nullptr;
        }
        return slot.cell.get();
    }
    const Closure* resolve_closure(VjValue value, std::string& error) const {
        if (thread_ != current_thread_id()) { error = "closure requires its execution thread"; return nullptr; }
        const auto authority = references_.lock();
        if (!authority || value.tag != VJ_VALUE_FUNCTION_ID || value.auxiliary != authority->value_arena || !is_closure(value.payload)) {
            error = "closure has a foreign logical callable owner"; return nullptr;
        }
        const auto found = closures_.find(value.payload);
        if (found == closures_.end()) { error = "closure is stale or belongs to another environment store"; return nullptr; }
        return found->second.get();
    }
    static std::optional<std::uint64_t> identity(std::string& error) {
        auto next = next_closure_.load(std::memory_order_relaxed);
        while (next < closure_bit) {
            if (next_closure_.compare_exchange_weak(next, next + 1, std::memory_order_relaxed)) return closure_bit | next;
        }
        error = "closure identity namespace exhausted"; return {};
    }
    explicit ComponentEnvironmentStore(std::shared_ptr<const CheckedComponentProgram> program, std::uint32_t limit)
        : program_(std::move(program)), limit_(limit) {
        std::uint32_t depth=0;
        for(const auto& layout:program_->shapes()->layouts())depth=std::max(depth,layout.traversal_depth);
        traversal_.resize(2*std::size_t(depth));
    }
    static bool commit_words(Cell& cell,std::span<const std::uint64_t> words,std::string& error){
        const auto width=cell.storage.size()/2;
        if(words.size()!=width){error="cell publication width differs from its canonical shape";return false;}
        if(width){
            std::memmove(cell.storage.data()+width,words.data(),width*sizeof(std::uint64_t));
            std::memmove(cell.storage.data(),cell.storage.data()+width,width*sizeof(std::uint64_t));
        }
        cell.initialized=true;return true;
    }
public:
    ComponentEnvironmentStore(const ComponentEnvironmentStore&) = delete;
    ComponentEnvironmentStore& operator=(const ComponentEnvironmentStore&) = delete;
    ~ComponentEnvironmentStore() { if (thread_ != current_thread_id() || busy_) std::terminate(); }
    static std::shared_ptr<ComponentEnvironmentStore> create(std::shared_ptr<const CheckedComponentProgram> program,
        std::uint32_t limit, std::string& error) {
        error.clear(); if (!program || !limit) { error = "environment store requires its admitted program and positive capacity"; return {}; }
        return std::shared_ptr<ComponentEnvironmentStore>(new ComponentEnvironmentStore(std::move(program), limit));
    }
    bool bind(std::shared_ptr<const ComponentReferenceOwner> references, std::shared_ptr<ConstructionRoots> roots, std::string& error) {
        error.clear(); if (!enter(error)) return false;
        if (bound_ || !references || !roots || !roots->idle() || roots->references_.get() != references.get() ||
            !references->value_arena || !references->task_arena || !references->context || !references->validate) {
            error = "environment binding requires exact fresh reference/root owners"; return false;
        }
        references_ = references; roots_ = roots; bound_ = true; return true;
    }
    bool belongs_to(const CheckedComponentProgram& program, const ComponentReferenceOwner& refs,
        const ConstructionRoots& roots) const noexcept {
        return thread_ == current_thread_id() && program_.get() == &program &&
            references_.lock().get() == &refs && roots_.lock().get() == &roots;
    }
    bool allocation_blocked(bool cell, std::string& error) const {
        error.clear(); if (!enter(error)) return false;
        return cell ? free_.empty() && cells_.size() >= limit_ : closures_.size() >= limit_;
    }
    static bool is_closure(std::uint64_t payload) noexcept { return (payload & closure_bit) != 0; }
    std::uint32_t cell_arena() const noexcept { return cell_arena_.id(); }
    const auto& program() const noexcept { return program_; }
    std::optional<VjValue> cell(std::uint32_t type_word, std::string& error) {
        auto roots = mutation(error); if (!roots) return {};
        if (!type_word || program_->shapes()->graph().identity(type_word - 1) != std::optional(type_word)) {
            error = "cell requires a canonical component type"; return {};
        }
        if (free_.empty() && cells_.size() >= limit_) { error = "captured cell capacity exhausted"; return {}; }
        const auto width=program_->shapes()->layouts()[type_word-1].words;
        if(std::size_t(width)>SIZE_MAX/2){error="captured cell storage size overflows";return {};}
        Busy guard(busy_); auto pending = std::make_unique<Cell>(type_word,width);
        const auto index = free_.empty() ? static_cast<std::uint32_t>(cells_.size()) : free_.back();
        if (free_.empty()) cells_.emplace_back(); else free_.pop_back();
        auto& slot = cells_[index]; slot.cell = std::move(pending); if (debt_ != UINT64_MAX) ++debt_;
        return VjValue{VJ_VALUE_HEAP_HANDLE, cell_arena_.id(), (std::uint64_t(slot.generation) << 32) | (std::uint64_t(index) + 1)};
    }
    bool validate_cell(VjValue cell, std::uint32_t type_word, std::string& error) const {
        const auto* entry = resolve_cell(cell, error); if (!entry) return false;
        if (entry->type_word != type_word) { error = "captured cell shape differs from its frozen capture"; return false; }
        return true;
    }
    bool set(VjValue cell, ValueConstruction& value, std::string& error) {
        auto roots = mutation(error); if (!roots) return false; Busy guard(busy_);
        auto* entry = resolve_cell(cell, error); if (!entry) return false;
        auto authority = references_.lock();
        if (!value.belongs_to(*program_->shapes(), *authority, entry->type_word, *roots)) {
            error = "cell replacement requires its exact canonical construction domain"; return false;
        }
        if(!value.enter(error))return false;ValueConstruction::Busy value_guard(value.busy_);
        if(!value.complete(error) || !commit_words(*entry,value.words_,error))return false;
        value.finish(ValueConstruction::State::Committed);return true;
    }
    bool assign(VjValue cell,const ComponentValueAccess::CanonicalValue& value,std::string& error){
        auto roots=mutation(error);if(!roots)return false;Busy guard(busy_);
        auto* entry=resolve_cell(cell,error);if(!entry)return false;
        const auto authority=references_.lock();
        if(value.borrow_->owner_!=program_->shapes().get() || value.borrow_->references_.get()!=authority.get() ||
            !value.borrow_->valid(value,error) || value.shape_+1!=entry->type_word){
            if(error.empty())error="cell assignment requires its exact live canonical borrow and type";return false;
        }
        return commit_words(*entry,value.words_,error);
    }
    template<class Reader>
    bool borrow_cell(VjValue cell, Reader&& reader, std::string& error) {
        auto roots = mutation(error); if (!roots) return false; Busy guard(busy_);
        auto* entry = resolve_cell(cell, error); if (!entry) return false;
        if (!entry->initialized) { error = "captured cell is uninitialized"; return false; }
        return reader(entry->words(),error);
    }
    struct CaptureView { std::span<const std::uint64_t> words; VjValue cell{}; };
    class CaptureViews final {
        friend class ComponentEnvironmentStore;
        const CheckedComponentProgram::ClosureSite& plan_;
        std::span<const std::uint64_t> words_;
        std::uint32_t arena_;
        CaptureViews(const CheckedComponentProgram::ClosureSite& plan,std::span<const std::uint64_t> words,std::uint32_t arena)
            :plan_(plan),words_(words),arena_(arena){}
    public:
        CaptureViews(const CaptureViews&)=delete;
        CaptureViews& operator=(const CaptureViews&)=delete;
        std::size_t size()const noexcept{return plan_.captures.size();}
        CaptureView operator[](std::size_t index)const noexcept{
            if(index>=size())std::terminate();const auto& capture=plan_.captures[index];
            if(capture.shared)return {{},{VJ_VALUE_HEAP_HANDLE,arena_,words_[capture.offset]}};
            return {words_.subspan(capture.offset,capture.words),{}};
        }
    };
    class CaptureWriter final {
        friend class ComponentEnvironmentStore;
        ComponentEnvironmentStore& owner_;
        const CheckedComponentProgram::ClosureSite& plan_;
        Closure& pending_;
        std::shared_ptr<const ComponentReferenceOwner> authority_;
        std::size_t cursor_=0;
        bool failed_=false;
        CaptureWriter(ComponentEnvironmentStore& owner,const CheckedComponentProgram::ClosureSite& plan,
            Closure& pending,std::shared_ptr<const ComponentReferenceOwner> authority)
            :owner_(owner),plan_(plan),pending_(pending),authority_(std::move(authority)){}
        bool reject(std::string& error,const char* message){failed_=true;error=message;return false;}
        const CheckedComponentProgram::Capture* next(bool shared,std::string& error){
            if(owner_.thread_!=current_thread_id()){error="capture writer requires its owner thread";return nullptr;}
            const auto roots=owner_.roots_.lock();
            if(!owner_.busy_ || !roots){reject(error,"capture writer has no active environment owner scope");return nullptr;}
            if(!roots->idle()){reject(error,"capture writer requires its idle root domain");return nullptr;}
            if(failed_ || cursor_>=plan_.captures.size()){
                reject(error,"capture writer has no remaining capture in its admitted site");return nullptr;
            }
            if(plan_.captures[cursor_].shared!=shared){reject(error,"capture writer mode differs from its admitted capture");return nullptr;}
            return &plan_.captures[cursor_];
        }
        bool copied(const CheckedComponentProgram::Capture& spec,std::span<const std::uint64_t> words,std::string& error){
            if(words.size()!=spec.words)return reject(error,"canonical capture width differs from its frozen layout");
            if(!words.empty())std::copy(words.begin(),words.end(),pending_.words.begin()+spec.offset);
            ++cursor_;return true;
        }
    public:
        CaptureWriter(const CaptureWriter&)=delete;
        CaptureWriter& operator=(const CaptureWriter&)=delete;
        bool copy(const ComponentValueAccess::CanonicalValue& value,std::string& error){
            const auto* spec=next(false,error);if(!spec)return false;
            if(value.borrow_->owner_!=owner_.program_->shapes().get() || value.borrow_->references_.get()!=authority_.get() ||
                !value.borrow_->valid(value,error) || value.shape_+1!=spec->type_word){
                failed_=true;if(error.empty())error="capture copy requires its exact live canonical borrow and type";return false;
            }
            return copied(*spec,value.words_,error);
        }
        bool copy_cell(VjValue value,std::string& error){
            const auto* spec=next(false,error);if(!spec)return false;
            const auto* cell=owner_.resolve_cell(value,error);
            if(!cell){failed_=true;return false;}
            if(cell->type_word!=spec->type_word || !cell->initialized)return reject(error,"capture copy requires its initialized exact cell type");
            return copied(*spec,cell->words(),error);
        }
        bool share(VjValue cell,std::string& error){
            const auto* spec=next(true,error);if(!spec)return false;
            if(!owner_.validate_cell(cell,spec->type_word,error)){failed_=true;return false;}
            pending_.words[spec->offset]=cell.payload;++cursor_;return true;
        }
    };
private:
    std::optional<VjValue> publish_closure(std::unique_ptr<Closure> pending,
        const ComponentReferenceOwner& authority,std::string& error){
        const auto id=identity(error);if(!id)return {};
        closures_.emplace(*id,std::move(pending));if(debt_!=UINT64_MAX)++debt_;
        return VjValue{VJ_VALUE_FUNCTION_ID,authority.value_arena,*id};
    }
public:
    template<class Produce>
    std::optional<VjValue> build_closure(std::size_t site,Produce&& produce,std::string& error){
        auto roots=mutation(error);if(!roots)return {};
        if(site>=program_->closure_sites().size() || closures_.size()>=limit_){error="closure site or capacity is unavailable";return {};}
        Busy guard(busy_);const auto authority=references_.lock();const auto& plan=program_->closure_sites()[site];
        auto pending=std::make_unique<Closure>(Closure{site,std::vector<std::uint64_t>(plan.payload_words)});
        CaptureWriter writer(*this,plan,*pending,authority);
        if(!produce(writer,error) || writer.failed_ || writer.cursor_!=plan.captures.size() || !roots->idle()){
            if(error.empty())error="closure capture producer did not finish in its active owner scope";return {};
        }
        return publish_closure(std::move(pending),*authority,error);
    }
    // Capture storage ownership transfers on invocation, including failure.
    std::optional<VjValue> closure(std::size_t site, std::vector<Capture> captures, std::string& error) {
        auto roots = mutation(error); if (!roots) return {};
        if (site >= program_->closure_sites().size() || closures_.size() >= limit_) { error = "closure site or capacity is unavailable"; return {}; }
        const auto& plan = program_->closure_sites()[site];
        if (captures.size() != plan.captures.size()) { error = "closure capture count differs from its frozen site"; return {}; }
        Busy guard(busy_); auto authority = references_.lock();
        for (std::size_t i = 0; i < captures.size(); ++i) {
            const auto& item = captures[i]; const auto& spec = plan.captures[i];
            if (spec.shared) {
                if (item.value || !validate_cell(item.cell, spec.type_word, error)) return {};
            } else {
                if (!item.value || item.cell.payload || !item.value->belongs_to(*program_->shapes(), *authority, spec.type_word) ||
                    !item.value->borrow([](auto, auto&) { return true; }, error)) {
                    if (error.empty()) error = "closure snapshot has a foreign or incomplete captured value"; return {};
                }
            }
        }
        auto pending=std::make_unique<Closure>(Closure{site,std::vector<std::uint64_t>(plan.payload_words)});
        for(std::size_t i=0;i<captures.size();++i){const auto& spec=plan.captures[i];
            if(spec.shared)pending->words[spec.offset]=captures[i].cell.payload;
            else if(!captures[i].value->borrow([&](auto words,auto& detail){
                if(words.size()!=spec.words){detail="closure snapshot width differs from its frozen layout";return false;}
                if(!words.empty())std::copy(words.begin(),words.end(),pending->words.begin()+spec.offset);return true;
            },error))return {};
        }
        return publish_closure(std::move(pending),*authority,error);
    }
    bool validate_callable(std::uint32_t shape, VjValue value, std::string& error) const {
        const auto* closure = resolve_closure(value, error); if (!closure) return false;
        const auto& graph = program_->shapes()->graph();
        const auto& plan = program_->closure_sites()[closure->site];
        const auto signature = plan.signature;
        if (shape >= graph.nodes().size() || graph.nodes()[shape].kind != IR_TYPE_FUNCTION ||
            !signature || signature > graph.nodes().size() ||
            !graph.structurally_equivalent(shape, signature - 1)) {
            error = "closure signature differs from its admitted callable shape (shape=" +
                std::to_string(shape) + ", signature=" + std::to_string(signature) +
                ", site=" + std::to_string(closure->site) +
                ", caller=" + std::to_string(plan.caller) +
                ", target=" + std::to_string(plan.target) + ")";
            return false;
        }
        return true;
    }
    // Authenticate one existing closure against a separately prepared
    // candidate target. The environment continues to own the closure and
    // captured cells; this check does not grant cross-generation execution.
    bool verify_candidate_closure(VjValue value,
        const std::shared_ptr<const CheckedComponentProgram>& candidate,
        const std::shared_ptr<const CheckedComponentProgram::FunctionPlan>& target_plan,
        std::string& error) const {
        error.clear();
        if (!enter(error)) return false;
        if (!candidate || !target_plan || !target_plan->frame || !target_plan->target ||
            candidate->shapes().get()!=program_->shapes().get()) {
            error="candidate closure requires the existing value authority and a pinned plan";return false;
        }
        const auto* closure=resolve_closure(value,error);
        if (!closure || closure->site>=program_->closure_sites().size()) {
            if (error.empty()) error="candidate closure has no original site";
            return false;
        }
        const auto& site=program_->closure_sites()[closure->site];
        if (!site.target_identity || site.target>=candidate->functions().size() ||
            !candidate->function_owner(site.target) ||
            *candidate->function_owner(site.target)!=*site.target_identity ||
            !candidate->is_current_function_plan(site.target,target_plan.get()) ||
            target_plan->target->signature()!=site.signature ||
            target_plan->frame->owner().get()!=program_->shapes().get()) {
            error="candidate closure target or plan differs from its original authority";return false;
        }
        const auto& ranges=target_plan->frame->ranges().values;
        const auto& layouts=program_->shapes()->layouts();
        for (const auto& capture:site.captures) {
            const auto local=std::size_t(target_plan->local_base)+capture.target_local;
            if (!capture.type_word || capture.type_word-1>=layouts.size() || local>=ranges.size() ||
                ranges[local].shape!=capture.type_word-1 ||
                (capture.shared && target_plan->frame->binding_index(static_cast<std::uint32_t>(local))==UINT32_MAX) ||
                capture.words!=(capture.shared ? 1u : layouts[capture.type_word-1].words) ||
                capture.offset>closure->words.size() || capture.words>closure->words.size()-capture.offset) {
                error="candidate closure capture differs from its original layout";return false;
            }
            if (capture.shared && !validate_cell(
                VjValue{VJ_VALUE_HEAP_HANDLE,cell_arena_.id(),closure->words[capture.offset]},
                capture.type_word,error)) return false;
        }
        if (!candidate->is_current_function_plan(site.target,target_plan.get())) {
            error="candidate closure target plan became stale";return false;
        }
        error.clear();return true;
    }
    // Reader cannot collect, reenter, or retain capture views.
    template<class Reader>
    bool borrow_closure(VjValue value, Reader&& reader, std::string& error) {
        auto roots = mutation(error); if (!roots) return false; Busy guard(busy_);
        const auto* closure = resolve_closure(value, error); if (!closure) return false;
        const auto& plan=program_->closure_sites()[closure->site];
        const CaptureViews captures(plan,closure->words,cell_arena_.id());
        return reader(plan,captures,error);
    }
    // Freeze the immutable part of a repeatedly invoked closure once. The
    // closure itself remains the GC root; prepared snapshots only avoid
    // repeating capture-plan lookup and shape validation at every request.
    std::shared_ptr<const PreparedClosure> prepare_closure(VjValue value, std::string& error) {
        auto roots = mutation(error); if (!roots) return {};
        Busy guard(busy_);
        const auto* closure = resolve_closure(value, error); if (!closure) return {};
        if (closure->site >= program_->closure_sites().size()) {
            error = "closure site is outside its admitted program"; return {};
        }
        const auto authority = references_.lock();
        const auto& plan = program_->closure_sites()[closure->site];
        auto prepared = std::make_shared<PreparedClosure>();
        prepared->closure = value;
        prepared->target = plan.target;
        prepared->signature = plan.signature;
        prepared->captures.reserve(plan.captures.size());
        for (const auto& spec : plan.captures) {
            PreparedCapture capture;
            capture.shared = spec.shared;
            capture.target_local = spec.target_local;
            capture.type_word = spec.type_word;
            capture.words = spec.words;
            if (spec.shared) {
                if (spec.offset >= closure->words.size()) {
                    error = "prepared closure shared capture offset is invalid"; return {};
                }
                capture.cell = VjValue{VJ_VALUE_HEAP_HANDLE, cell_arena_.id(), closure->words[spec.offset]};
                if (!validate_cell(capture.cell, spec.type_word, error)) return {};
            } else {
                if (spec.offset > closure->words.size() ||
                    spec.words > closure->words.size() - spec.offset) {
                    error = "prepared closure capture range is invalid"; return {};
                }
                capture.snapshot.assign(closure->words.begin() + spec.offset,
                                        closure->words.begin() + spec.offset + spec.words);
            }
            prepared->captures.push_back(std::move(capture));
        }
        (void)authority;
        return prepared;
    }
    bool collection_due(std::string& error) const {
        error.clear(); if (!enter(error)) return false;
        return debt_ >= std::max(std::uint32_t{1}, limit_ / 2);
    }
};

} // namespace vj::engine::cpp
