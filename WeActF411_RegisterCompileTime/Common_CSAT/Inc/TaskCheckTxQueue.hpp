#ifndef _TASKCHECKTXQUEUE_HPP_
#define _TASKCHECKTXQUEUE_HPP_

#include "Task.hpp"
#include "RegistrationManager.hpp"
#include "canard_adapter.hpp"

class TaskCheckTxQueue : public Task
{
public:
    TaskCheckTxQueue(uint32_t interval, uint32_t tick, CanardAdapter& adapter)
        : Task(interval, tick)
        , canard_adapter(adapter)
    {}

    void handleTask();

protected:
    CanardAdapter& canard_adapter;
};

inline void TaskCheckTxQueue::handleTask()
{
	log(LOG_LEVEL_DEBUG, "TaskCheckTxQueue queue capacity %d size %d\r\n", canard_adapter.que.capacity, canard_adapter.que.size);
    tx_drainer.irq_safe_drain();
}

#endif // _TASKCHECKTXQUEUE_HPP_
