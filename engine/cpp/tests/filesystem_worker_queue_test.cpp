#include "vj/filesystem_worker_queue.hpp"
#include "vj/host_loop.hpp"
#include <cassert>
#include <set>
#include <unistd.h>
using namespace vj::engine::cpp;
using namespace std::chrono_literals;
int main() {
    const auto root = std::filesystem::canonical(std::filesystem::temp_directory_path()) /
        ("vj-filesystem-worker-" + std::to_string(::getpid()));
    assert(!std::filesystem::exists(root)); std::filesystem::create_directory(root);
    struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code error;
        std::filesystem::remove_all(path,error); } } cleanup{root};
    using O = NativeFilesystemOperation;
    std::error_code error;
    FilesystemWorkerQueue queue(2,1);
    FilesystemWorkerQueue::Request first{1,O::WriteBytesNew,root,"binary",{0,42,0,255}};
    assert(queue.submit(first,error));
    const auto deadline = std::chrono::steady_clock::now()+5s;
    while (!queue.pending_results()) {
        assert(std::chrono::steady_clock::now()<deadline); std::this_thread::sleep_for(1ms);
    }
    FilesystemWorkerQueue::Request rejected{2,O::Metadata,root,"binary",{}};
    assert(!queue.submit(rejected,error) && rejected.path=="binary" && rejected.id==2);
    auto done=queue.take(); assert(done && done->id==1 && std::get<bool>(done->result));
    assert(queue.submit(rejected,error)); done=queue.wait_take(5s);
    assert(done && done->id==2 && std::get<NativeFileMetadata>(done->result).length==4);
    FilesystemWorkerQueue::Request invalid{3,O::Exists,root,std::string("a\0b",3),{}};
    assert(!queue.submit(invalid,error) && invalid.path.size()==3);
    invalid.path="binary"; invalid.contents={42};
    assert(!queue.submit(invalid,error) && invalid.contents.size()==1);
    invalid.contents.clear(); invalid.operation=O::Metadata; invalid.path="missing";
    assert(queue.submit(invalid,error)); done=queue.wait_take(5s);
    assert(done && std::get<std::error_code>(done->result));
    invalid={4,O::WriteBytesNew,root,"binary",{42}};
    assert(queue.submit(invalid,error));done=queue.wait_take(5s);
    assert(done && !std::get<bool>(done->result));
    invalid={5,O::RemoveFile,root,"binary",{}}; assert(queue.submit(invalid,error));
    queue.stop();done=queue.take(); assert(done && std::get<bool>(done->result));
    invalid={6,O::Exists,root,"binary",{}};
    assert(!queue.submit(invalid,error) && invalid.path=="binary"); queue.stop();

    // Actual native workers wake the program loop without a listener, polling,
    // allocated completion callback, or VM access on the worker thread.
    HostLoop loop;
    FilesystemWorkerQueue concurrent(4,32,[](void* state) noexcept {
        static_cast<HostLoop*>(state)->wake();
    }, &loop);
    const auto owner=std::this_thread::get_id(); std::set<std::uint64_t> completed;
    loop.watch(&concurrent,[&] {
        assert(std::this_thread::get_id()==owner);
        while (auto result=concurrent.take()) {
            assert(std::get<bool>(result->result));
            assert(completed.insert(result->id).second); loop.release_work();
        }
    });
    for (std::uint64_t i=0;i<32;++i) {
        FilesystemWorkerQueue::Request request{i,O::WriteBytesNew,root,"job"+std::to_string(i),{0,42,255}};
        loop.retain_work(); assert(concurrent.submit(request,error));
    }
    loop.run(); assert(completed.size()==32); concurrent.stop(); loop.unwatch(&concurrent);
    for (std::uint64_t i=0;i<32;++i)
        assert(std::filesystem::file_size(root / ("job"+std::to_string(i)))==3);
}
