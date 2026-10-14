#include "vj/database_task_timeline.hpp"
#include <cassert>
#include <string_view>
using namespace vj::engine::cpp;
int main(int argc, char** argv) {
    assert(argc == 2);
    const std::string_view mode(argv[1]);
    DatabaseTaskTimeline observer(mode == "drop" ? 1 : 16);
    if (mode == "disabled") {
        assert(!observer.enabled());
        DatabaseTaskTimeline::Row row;
        observer.admit(row, 1, 1); observer.stamp(row.taken); observer.retire(row);
        assert(row.id == 0 && row.admitted == 0 && row.taken == 0);
        return 0;
    }
    assert(observer.enabled());
    const auto add = [&](std::uint64_t id, bool worker) {
        DatabaseTaskTimeline::Row row;
        observer.admit(row, id, 42);
        const auto start = row.admitted;
        row.settlement_end = start + 110;
        row.origin = {17, id};
        if (worker) {
            row.submit_attempt = start + 10;
            row.worker = {start + 20, start + 50, 7};
            row.taken = start + 80;
            row.queue_accepted = true; row.published = true;
            row.native_attempt_count=1;row.native_active_wall_ns=30;row.native_active_cpu_ns=7;
            if(mode=="resumed") {
                row.submit_attempt=start+40;row.worker={start+50,start+80,7};row.taken=start+90;
                row.native_attempt_count=3;row.native_active_wall_ns=40;
                row.native_active_cpu_ns=19;row.parked_ns=20;
            }
        } else row.outcome = DatabaseTaskTimeline::Outcome::Shutdown;
        if (mode == "backward") row.taken = start + 19;
        if (mode == "missing") row.worker.end = 0;
        if (mode == "settlement-failed") row.settlement_ok = false;
        if (mode == "queue-rejected") {
            row.worker = {}; row.taken = 0; row.queue_accepted = false; row.published = false;
            row.submit_attempt = row.admitted + 10;
            row.settlement_end = row.admitted + 110;
            row.outcome = DatabaseTaskTimeline::Outcome::QueueRejected;
            row.native_attempt_count=0;row.native_active_wall_ns=0;row.native_active_cpu_ns=0;
        }
        if (mode == "window-overflow") row.settlement_end += 4096ULL * 1'000'000'000;
        observer.retire(row);
    };
    add(1, mode != "shutdown");
    if (mode == "drop") add(2, true);
    if (mode == "window-large") for (std::uint64_t id = 2; id <= 300'000; ++id) add(id, true);
}
