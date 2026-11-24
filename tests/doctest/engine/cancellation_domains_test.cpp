#include "doctest/doctest.h"

#include "vj/cancellation_domains.hpp"

TEST_CASE("cancellation domains propagate requests and retire pinned trees") {
    using Domains = vj::engine::cpp::CancellationDomains;
    Domains domains(41), foreign(42), same_owner(41);
    const auto root = *domains.create();
    REQUIRE(!same_owner.pin(root, Domains::Pin::Task));
    REQUIRE(!domains.pin(root, static_cast<Domains::Pin>(99)));
    REQUIRE(!domains.acknowledge(root, static_cast<Domains::Pin>(99)));
    const auto child = *domains.create(root);
    const auto sibling = *domains.create(root);
    const auto grandchild = *domains.create(child);
    REQUIRE(domains.pin(child, Domains::Pin::Task));
    REQUIRE(domains.pin(child, Domains::Pin::NativeOperation));
    REQUIRE(domains.pin(grandchild, Domains::Pin::Capability));
    REQUIRE(domains.cancel(grandchild, "earlier"));
    REQUIRE(domains.cancel(child, "request aborted"));
    REQUIRE(*domains.cause(grandchild) == "earlier");
    REQUIRE(*domains.cause(child) == "request aborted");
    REQUIRE(domains.cancel(child, "later"));
    REQUIRE(*domains.cause(child) == "request aborted");
    REQUIRE(domains.state(sibling) == Domains::State::Active);
    REQUIRE(!domains.create(child));
    REQUIRE(!domains.pin(child, Domains::Pin::Task));
    REQUIRE(!domains.release(child));
    REQUIRE(!domains.release(root));
    REQUIRE(domains.acknowledge(child, Domains::Pin::Task));
    REQUIRE(domains.state(child) == Domains::State::Draining);
    REQUIRE(domains.acknowledge(child, Domains::Pin::NativeOperation));
    REQUIRE(domains.state(child) == Domains::State::Quiescent);
    REQUIRE(!domains.release(grandchild));
    REQUIRE(domains.acknowledge(grandchild, Domains::Pin::Capability));
    REQUIRE(domains.release(grandchild));
    REQUIRE(domains.state(child) == Domains::State::Quiescent);
    REQUIRE(domains.pin(child, Domains::Pin::Capability));
    REQUIRE(!domains.release(child));
    REQUIRE(domains.state(child) == Domains::State::Quiescent);
    REQUIRE(domains.acknowledge(child, Domains::Pin::Capability));
    REQUIRE(domains.release(child));
    const auto reused = *domains.create(root);
    REQUIRE(reused.slot == child.slot);
    REQUIRE(reused.generation != child.generation);
    REQUIRE(!domains.cancel(child, "stale"));
    REQUIRE(!foreign.pin(reused, Domains::Pin::Task));
    REQUIRE(!domains.acknowledge(reused, Domains::Pin::NativeOperation));
    REQUIRE(domains.release(reused));
    REQUIRE(domains.release(sibling));
    REQUIRE(domains.cancel(root, "shutdown"));
    REQUIRE(domains.state(root) == Domains::State::Quiescent);
    REQUIRE(domains.release(root));
    Domains siblings(44);
    const auto parent = *siblings.create();
    const auto tail = *siblings.create(parent);
    const auto middle = *siblings.create(parent);
    const auto head = *siblings.create(parent);
    REQUIRE(siblings.release(middle));
    const auto recycled = *siblings.create(parent);
    REQUIRE(recycled.slot == middle.slot);
    REQUIRE(siblings.cancel(parent, "shutdown"));
    REQUIRE(siblings.state(parent) == Domains::State::Quiescent);
    REQUIRE(siblings.release(head));
    REQUIRE(siblings.release(recycled));
    REQUIRE(siblings.release(tail));
    REQUIRE(siblings.release(parent));
    // Deep cancellation is iterative and retirement proceeds from leaves.
    Domains chain(43);
    std::vector<Domains::Identity> ids{*chain.create()};
    for (int depth = 0; depth < 128; ++depth) ids.push_back(*chain.create(ids.back()));
    REQUIRE(chain.cancel(ids.front(), "shutdown"));
    REQUIRE(*chain.cause(ids.back()) == "shutdown");
    for (auto iterator = ids.rbegin(); iterator != ids.rend(); ++iterator) REQUIRE(chain.release(*iterator));
}
