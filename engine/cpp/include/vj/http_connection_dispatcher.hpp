#pragma once

#ifndef _WIN32
#include "vj/component_http_job_coordinator.hpp"
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>
#include <unistd.h>

namespace vj::engine::cpp {

// A single acceptor owns this dispatcher. Each destination owns its own
// bounded completion queue and closes admission independently on drain.
class HttpConnectionDispatcher final {
    using Destination = std::shared_ptr<ComponentHttpJobCoordinator::ConnectionHandoff>;
    std::vector<Destination> destinations_;
    std::size_t next_ = 0;

public:
    explicit HttpConnectionDispatcher(std::vector<Destination> destinations)
        : destinations_(std::move(destinations)) {
        if (destinations_.empty() ||
            std::any_of(destinations_.begin(), destinations_.end(), [](const auto& entry) { return !entry; }))
            throw std::invalid_argument("HTTP connection dispatcher requires live destination handles");
    }

    // Takes ownership. Close on total rejection or a posting exception.
    // Posting exceptions propagate to the acceptor.
    bool dispatch(int descriptor, bool configured = false) {
        struct AcceptedConnection {
            int descriptor;
            ~AcceptedConnection() { if (descriptor >= 0) ::close(descriptor); }
        } connection{descriptor};
        if (descriptor < 0) return false;
        for (std::size_t attempt = 0; attempt < destinations_.size(); ++attempt) {
            const auto index = next_;
            next_ = (next_ + 1) % destinations_.size();
            if (destinations_[index]->transfer(descriptor, configured)) {
                connection.descriptor = -1;
                return true;
            }
        }
        return false;
    }
};

} // namespace vj::engine::cpp
#endif
