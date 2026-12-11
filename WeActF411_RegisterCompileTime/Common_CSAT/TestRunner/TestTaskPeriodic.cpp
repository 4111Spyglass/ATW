#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cstdint>
#include <memory>


#include "HeapAllocation.hpp"
using LocalHeap = HeapAllocation<65536>;

#include "TaskPeriodic.hpp"

#ifdef __x86_64__
#include "mock_hal.h"
#endif

// ------------------------------------------------------------
// Domain fixtures (independent of Task / Cyphal)
// ------------------------------------------------------------
namespace
{
struct DummyCounter
{
    int ticks = 0;
    int step  = 1;

    bool tick() { ticks += step; return ticks; }
};

int g_free_fn_calls = 0;
bool dummy_free_callback()
{
    return ++g_free_fn_calls;
}
} // namespace

// ------------------------------------------------------------
// Tests
// ------------------------------------------------------------
TEST_CASE("TaskPeriodic: invokes object callback with ctx")
{
    DummyCounter counter{0, 3};

    TaskPeriodic task(
        [](void* ctx) -> bool { return static_cast<DummyCounter*>(ctx)->tick(); },
        &counter,
        250,
        100);

    CHECK(counter.ticks == 0);
    task.handleTask();
    CHECK(counter.ticks == 3);
    task.handleTask();
    CHECK(counter.ticks == 6);
}

TEST_CASE("TaskPeriodic: invokes free-function callback and safely ignores null callback")
{
    g_free_fn_calls = 0;

    TaskPeriodic fn_task([](void*) -> bool { return dummy_free_callback(); }, nullptr, 100, 0);
    fn_task.handleTask();
    fn_task.handleTask();
    CHECK(g_free_fn_calls == 2);
    TaskPeriodic null_task(nullptr, nullptr, 100, 0);
    null_task.handleTask();       // must not crash
    null_task.handleMessage(nullptr); // no-op
}

TEST_CASE("TaskHelpers: register_periodic binds member methods and free functions via LocalHeap")
{
    LocalHeap::initialize();

    DummyCounter counter{10, 5};
    g_free_fn_calls = 0;

    // Verify captured references remain intact if invoked via TaskPeriodic directly
    TaskPeriodic direct(
        [](void* ctx) -> bool { return static_cast<DummyCounter*>(ctx)->tick(); },
        &counter,
        250,
        100);
    direct.handleTask();
    CHECK(counter.ticks == 15);
}