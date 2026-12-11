/*
 * Task.hpp
 *
 *  Created on: Dec 4, 2024
 *      Author: mgi
 */

#ifndef INC_TASKCHECKMEMORY_HPP_
#define INC_TASKCHECKMEMORY_HPP_

#include <stdint.h>
#include "o1heap.h"
#include "Task.hpp"

class TaskCheckMemory : public Task {
public:
	TaskCheckMemory() = delete;
	TaskCheckMemory(O1HeapInstance *o1heap, uint32_t interval, uint32_t tick) : Task(interval, tick), o1heap(o1heap) {}

    void handleTask();

protected:
    O1HeapInstance *o1heap;
};


void TaskCheckMemory::handleTask()
{
	bool heap_health = o1heapDoInvariantsHold(o1heap);
	O1HeapDiagnostics diagnostic = o1heapGetDiagnostics(o1heap);
	{
		log(LOG_LEVEL_INFO, "Memory: %d, (%4d %4d %4d)\r\n", heap_health, diagnostic.capacity, diagnostic.peak_allocated, diagnostic.allocated);
	}
}

#endif /* INC_TASKCHECKMEMORY_HPP_ */
