#include "doctest/doctest.h"
extern "C" {
#include "libusockets.h"
#include "internal/internal.h"
}

// Closing a timer from another native callback must invalidate already-fetched
// events before freeing its poll storage. No sleeps or event ordering guesses.
TEST_CASE("native timer ready queue retirement") {
    auto* loop=us_create_loop(nullptr,[](us_loop_t*) {},[](us_loop_t*) {},[](us_loop_t*) {},0);
    REQUIRE(loop);
    const auto initial=loop->num_polls;
    auto* timer=us_create_timer(loop,0,0);
    auto* other=us_create_timer(loop,0,0);
    REQUIRE((timer && other && loop->num_polls==initial+2));
    loop->current_ready_poll=0;
#ifdef LIBUS_USE_EPOLL
    loop->num_ready_polls=2;
    loop->ready_polls[0].data.ptr=other;
    loop->ready_polls[1].data.ptr=timer;
    us_timer_close(timer);
    REQUIRE(loop->ready_polls[1].data.ptr==nullptr);
    REQUIRE(loop->ready_polls[0].data.ptr==other);
#else
    loop->num_ready_polls=4;
    loop->ready_polls[0].udata=other;
    loop->ready_polls[1].udata=timer;
    loop->ready_polls[2].udata=other;
    loop->ready_polls[3].udata=timer;
    us_timer_close(timer);
    REQUIRE((loop->ready_polls[1].udata==nullptr && loop->ready_polls[3].udata==nullptr));
    REQUIRE((loop->ready_polls[0].udata==other && loop->ready_polls[2].udata==other));
#endif
    REQUIRE(loop->num_polls==initial+1);
    us_timer_close(other);
    REQUIRE(loop->num_polls==initial);
    loop->num_ready_polls=0;
    us_loop_free(loop);
}
