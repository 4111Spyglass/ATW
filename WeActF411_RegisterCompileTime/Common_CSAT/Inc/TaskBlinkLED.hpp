#pragma once

#include <stdint.h>
#include "Task.hpp"
#include "GpioPin.hpp"

template<typename LEDPin>
class TaskBlinkLED : public Task {
public:
TaskBlinkLED() = delete;
TaskBlinkLED(uint32_t interval, uint32_t tick) : Task(interval, tick) {}

    void handleTask();

protected:
	LEDPin led_pin_;
};

template<typename LEDPin>
void TaskBlinkLED<LEDPin>::handleTask()
{
	led_pin_.toggle();
}
