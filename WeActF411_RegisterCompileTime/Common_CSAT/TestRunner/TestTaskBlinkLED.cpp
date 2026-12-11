#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "mock_hal.h"
#include "TaskBlinkLED.hpp"
#include "ServiceManager.hpp"
#include <memory>

static constexpr uint32_t GPIOC_BASE = static_cast<uint32_t>(0xDEADBEEF); // value irrelevant for mock 

GPIO_TypeDef GPIOx;

using LEDPin  = GpioPin<GPIOC_BASE, GPIO_PIN_5>;
using TBlink = TaskBlinkLED<LEDPin>;
    
TEST_CASE("ServiceManager contains TBlink with expected configuration")
{
    uint32_t interval = 100;
    uint32_t tick = 0;

    ServiceManager service_manager{
        emplace_task<TBlink>(interval, tick)
    };

    static_assert(decltype(service_manager)::hasTask<TBlink>());

    CHECK(service_manager.taskCount() == 1);
    CHECK(service_manager.hasTask<TBlink>());
    CHECK(service_manager.getTask<TBlink>().getInterval() == interval);
    CHECK(service_manager.getTask<TBlink>().getShift() == tick);
}

TEST_CASE("TaskBlinkLED::handleTask toggles GPIO Pin") {
    // Create an instance of TaskBlinkLED
    uint32_t interval = 100;
    uint32_t tick = 0;
    auto task = TBlink(interval, tick);

    // Ensure the pin is initially reset
    HAL_GPIO_WritePin(&GPIOx, GPIO_PIN_5, GPIO_PIN_RESET);
    CHECK(HAL_GPIO_ReadPin(&GPIOx, GPIO_PIN_5) == GPIO_PIN_RESET);

    // Execute the task, which should toggle the pin
    task.handleTask();
    CHECK(HAL_GPIO_ReadPin(&GPIOx, GPIO_PIN_5) == GPIO_PIN_SET);

    // Execute the task again, which should toggle the pin back
    task.handleTask();
    CHECK(HAL_GPIO_ReadPin(&GPIOx, GPIO_PIN_5) == GPIO_PIN_RESET);
}

TEST_CASE("Task::handleTask execution test") {
    // Create instances of TaskBlinkLED
    uint32_t interval = 100;
    uint32_t tick = 0;
    auto task = TBlink(interval, tick);

    //Initialize the task
    task.initialize(0);
    CHECK(task.getLastTick() == tick + task.getShift());

    //Set tick such that we pass the check
    HAL_SetTick(interval + task.getLastTick() + 1);
    runTask(task);
    CHECK(HAL_GPIO_ReadPin(&GPIOx, GPIO_PIN_5) == GPIO_PIN_SET);

     //Set tick such that we don't pass the check
    HAL_SetTick(interval + task.getLastTick() - 1);
    runTask(task);
    CHECK(HAL_GPIO_ReadPin(&GPIOx, GPIO_PIN_5) == GPIO_PIN_SET);

}