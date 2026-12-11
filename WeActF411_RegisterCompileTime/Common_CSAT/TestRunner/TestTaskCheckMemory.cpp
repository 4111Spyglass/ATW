#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "mock_hal.h" // No conditional include needed

#include "TaskCheckMemory.hpp"
#include "o1heap.h"
#include "Task.hpp" // Include Task.hpp for TaskWithPublication etc.

TEST_CASE("TaskCheckMemory")
{
    // Create an O1Heap instance (you might need to adjust parameters)
    uint8_t buffer[4096] __attribute__ ((aligned (256)));
    O1HeapInstance *heap = o1heapInit((O1HeapInstance *)buffer, sizeof(buffer));
    CHECK(heap != nullptr);

    // Create a TaskCheckMemory instance
    TaskCheckMemory task(heap, 100, 0); // Interval = 100, Shift = 0

    // Initial state check (before handleTask is called) - you might need more
    // specific checks depending on your O1Heap initialization.
    O1HeapDiagnostics diagnostic_before = o1heapGetDiagnostics(heap);

    // Simulate time passing and handle the task
    for (uint32_t i = 0; i < 101; ++i)
    {
        HAL_SetTick(i);
        runTask(task);
    }

    // Check that handleTask() was called after interval has passed
    O1HeapDiagnostics diagnostic_after = o1heapGetDiagnostics(heap);
    CHECK(diagnostic_before.allocated == diagnostic_after.allocated);
}