// TaskPeriodic.hpp
#pragma once

#include <cstdint>
#include <memory>
#include "Task.hpp"

#include "Logger.hpp"

class TaskPeriodic : public Task
{
public:
    using Callback = bool (*)(void*);

    TaskPeriodic() = delete;
    TaskPeriodic(Callback cb, void* ctx, uint32_t interval, uint32_t tick)
        : Task(interval, tick), cb_(cb), ctx_(ctx) {}

    void handleMessage(std::shared_ptr<CyphalTransfer>) {}

    void handleTask() 
    {
        bool ok{false};
        if (cb_)
            ok = cb_(ctx_);
        log(LOG_LEVEL_INFO, "TaskPeriodic: %p -> %p: %d\r\n", (void*)ctx_, (void*)cb_, ok);
    }

private:
    Callback cb_;
    void*    ctx_;
};

