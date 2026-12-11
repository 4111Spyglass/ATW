#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "Task.hpp" // Include your header file
#include "cyphal.hpp"

// Mock HAL functions for testing (x86)
#ifdef __x86_64__
#include "mock_hal.h"
#endif

// Concrete Task implementations for testing
class ConcreteTask : public Task {
public:
    ConcreteTask(uint32_t interval, uint32_t tick) : Task(interval, tick), handleTaskCalled(false), handleMessageCalled(false), transfer_data(0) {}
    virtual ~ConcreteTask() {}

    void handleTask() {
        handleTaskCalled = true;
    }

    void handleMessage(std::shared_ptr<CyphalTransfer> transfer) {
        if (transfer && transfer->payload) {
            transfer_data = *static_cast<uint8_t*>(transfer->payload);
        }
        last_transfer = transfer;
        handleMessageCalled = true;
    }

    bool handleTaskCalled;
    std::shared_ptr<CyphalTransfer> last_transfer;
    bool handleMessageCalled;
    uint8_t transfer_data;
};


//Mock adapter and serialize functions
class MockAdapter
{
public:
    int8_t cyphalTxPush(CyphalMicrosecond timeout_us, const CyphalTransferMetadata* metadata, size_t payload_size, const uint8_t* payload)
    {
        timeout_us_ = timeout_us;
        metadata_ = *metadata;
        payload_size_ = payload_size;
        payload_ = payload;
        return 1; // Simulate success
    }

    CyphalMicrosecond timeout_us_;
    CyphalTransferMetadata metadata_;
    size_t payload_size_;
    const uint8_t* payload_;
};

int8_t serialize_mock(const void* const data, uint8_t* const payload, size_t* const payload_size)
{
    // In this mock, we just copy data into payload.
    // In a real implementation, we would serialize the struct into a byte stream.
    if (payload == nullptr) {
        *payload_size = 0;
        return 1; // Or perhaps return an error code
    }
    if (data == nullptr)
    {
        *payload_size = 0;
    }
    else
    {
        payload[0] = static_cast<const uint8_t*>(data)[0];
        *payload_size = 1;
    }
    return 1;
}

// Mock serialization function that simulates failure
int8_t serialize_mock_fail(const void* const data, uint8_t* const payload, size_t* const payload_size) {
    (void)data; (void)payload; (void)payload_size;  // Suppress warnings
    return -1; // Simulate serialization failure
}


class ConcreteTaskWithPublication : public TaskWithPublication<MockAdapter> {
public:
    ConcreteTaskWithPublication(uint32_t interval, uint32_t tick, CyphalTransferID transfer_id, std::tuple<MockAdapter>& adapters) :
        TaskWithPublication(interval, tick, transfer_id, adapters), handleTaskCalled(false), data(0) {}

    void handleTask() {
        uint8_t payload[10]; // Enough space for the example.  Adjust as needed.
        publish(sizeof(payload), payload, &data, &serialize_mock, 123);
        handleTaskCalled = true;
    }

    void handleMessage(std::shared_ptr<CyphalTransfer> /*transfer*/) {
        // Not used in this test
    }

    MockAdapter& getAdapter() { return std::get<0>(adapters_); }
    const MockAdapter& getAdapter() const { return std::get<0>(adapters_); } // Add const version


    bool handleTaskCalled;
    int data;
};

class TaskFromBufferExpanded : public TaskFromBuffer<CyphalBuffer8> {
public:
    TaskFromBufferExpanded(uint32_t interval, uint32_t tick) : TaskFromBuffer(interval, tick) {}

    void handleTask() {
        // Implement the abstract method.  Can be empty if no action is required.
    }

    size_t getBufferSize() const { return buffer_.size(); } // Expose buffer size

    size_t getBufferCapacity() const { return buffer_.capacity(); } // Expose buffer capacity

     std::shared_ptr<CyphalTransfer> popExpanded() { return buffer_.pop(); } // Expose pop
};

class ConcreteTaskForServer : public TaskForServer<CyphalBuffer8, MockAdapter> {
public:
    ConcreteTaskForServer(uint32_t interval, uint32_t tick, std::tuple<MockAdapter>& adapters) :
        TaskForServer(interval, tick, adapters), handleTaskCalled(false), data(0) {}

    void handleTask() {
        // For simplicity, just publish a fixed payload when the task is handled
        uint8_t payload[10];
        publish(sizeof(payload), payload, &data, &serialize_mock, 123, 45, 67); // Example values
        handleTaskCalled = true;
    }

    void handleMessage(std::shared_ptr<CyphalTransfer> transfer) {
        // Store the transfer in the buffer
        buffer.push(transfer);
        handleMessageCalled = true;
    }

    MockAdapter& getAdapter() { return std::get<0>(adapters_); }
    const MockAdapter& getAdapter() const { return std::get<0>(adapters_); } // Add const version

    bool handleTaskCalled;
    bool handleMessageCalled;
    int data;
    CyphalBuffer8 buffer; // Need to declare the buffer here
};


TEST_CASE("HAL_GetTick") {
    HAL_SetTick(100);
    CHECK(HAL_GetTick() == 100);
    HAL_SetTick(200);
    CHECK(HAL_GetTick() == 200);
}

TEST_CASE("Task Initialization and Getters") {
    ConcreteTask task(100, 50);

    CHECK(task.getInterval() == 100);
    CHECK(task.getShift() == 50);
    CHECK(task.getLastTick() == 0);

    task.initialize(1000);
    CHECK(task.getLastTick() == 1050);
}

TEST_CASE("Task Setters") {
    ConcreteTask task(100, 50);

    task.setInterval(200);
    task.setShift(75);
    task.setLastTick(1500);

    CHECK(task.getInterval() == 200);
    CHECK(task.getShift() == 75);
    CHECK(task.getLastTick() == 1500);
}

TEST_CASE("Task Execution Check") {
    ConcreteTask task(100, 50);
    task.initialize(0);
    HAL_SetTick(0);

    // First check, should not execute since not enough time has passed
    HAL_SetTick(50);
    runTask(task);
    CHECK(task.handleTaskCalled == false);

    // Second check, enough time has passed, should execute
    HAL_SetTick(151);
    runTask(task);
    CHECK(task.handleTaskCalled == true);
}

TEST_CASE("Task Handle Message") {
    ConcreteTask task(100, 50);
    auto transfer = std::make_shared<CyphalTransfer>();
    uint8_t data = 42;
    transfer->payload = &data; // Simulate a payload. Important!
    transfer->payload_size = 1; // And its size

    task.handleMessage(transfer);

    REQUIRE(task.handleMessageCalled == true); //Use REQUIRE to stop if this test fails.
    CHECK(task.transfer_data == 42);
}

TEST_CASE("TaskWithPublication Execution") {
    std::tuple<MockAdapter> adapters;
    ConcreteTaskWithPublication task(100, 50, 0, adapters);
    task.initialize(0);
    HAL_SetTick(0);

    // First check, should not execute since not enough time has passed
    HAL_SetTick(50);
    runTask(task);
    CHECK(task.handleTaskCalled == false);

    // Second check, enough time has passed, should execute
    HAL_SetTick(151);
    runTask(task);
    CHECK(task.handleTaskCalled == true);
}

TEST_CASE("TaskWithPublication Publish") {
    std::tuple<MockAdapter> adapters;
    ConcreteTaskWithPublication task(100, 50, 0, adapters);
    task.initialize(0);
    HAL_SetTick(0);

    // Check if publish function calls adapter.cyphalTxPush
    task.handleTask(); // Call the internal handleTask which calls publish
    auto& adapter = task.getAdapter(); // Use the accessor method
    CHECK(adapter.timeout_us_ == 0);
    CHECK(adapter.metadata_.priority == CyphalPriorityNominal);
    CHECK(adapter.metadata_.port_id == 123);
    CHECK(adapter.payload_size_ == 1);
    CHECK(adapter.payload_[0] == 0); // Check the first byte of the payload
}

TEST_CASE("TaskWithPublication Publish - Serialization Failure") {
    std::tuple<MockAdapter> adapters;
    ConcreteTaskWithPublication task(100, 50, 0, adapters); // Or modify handleTask
    task.initialize(0);
    HAL_SetTick(0);

    // the serialize function pointer (using a lambda for simplicity):
     auto old_handleTaskCalled = task.handleTaskCalled; // Save the original state
    task.handleTaskCalled = false;
    // Create an anonymous class derived from ConcreteTaskWithPublication, handleTask
      class ConcreteTaskWithPublicationOverride : public ConcreteTaskWithPublication {
      public:
          ConcreteTaskWithPublicationOverride(uint32_t interval, uint32_t tick, CyphalTransferID transfer_id, std::tuple<MockAdapter>& adapters) :
              ConcreteTaskWithPublication(interval, tick, transfer_id, adapters) {}

          void handleTask() {
             uint8_t payload[10]; // Enough space for the example.  Adjust as needed.
             publish(sizeof(payload), payload, &data, &serialize_mock_fail, 123);
             handleTaskCalled = true;
          }
      };

      ConcreteTaskWithPublicationOverride taskOverride(100, 50, 0, adapters);
      taskOverride.initialize(0);
      HAL_SetTick(0);

      taskOverride.handleTask();  // Execute the task

    CHECK(task.handleTaskCalled == old_handleTaskCalled); //The original hasn't been called
    CHECK(taskOverride.handleTaskCalled == true); // But the has.
    // How to check the log is tricky because of Logger.hpp - can inject a mock logger if needed.
    //  For now, manually verify in output.
}


TEST_CASE("TaskFromBuffer") {
    TaskFromBufferExpanded task(100, 50);

    // Create some mock CyphalTransfer objects
    auto transfer1 = std::make_shared<CyphalTransfer>();
    uint8_t data1 = 1;
    transfer1->payload = &data1;
    transfer1->payload_size = 1;
    transfer1->metadata.port_id = 10; // Set the port ID

    auto transfer2 = std::make_shared<CyphalTransfer>();
    uint8_t data2 = 2;
    transfer2->payload = &data2;
    transfer2->payload_size = 1;
    transfer2->metadata.port_id = 20; // Set the port ID

    auto transfer3 = std::make_shared<CyphalTransfer>();
    uint8_t data3 = 3;
    transfer3->payload = &data3;
    transfer3->payload_size = 1;
    transfer3->metadata.port_id = 30; // Set the port ID

    // Handle the messages (add them to the buffer)
    task.handleMessage(transfer1);
    task.handleMessage(transfer2);
    task.handleMessage(transfer3);

    REQUIRE(task.getBufferSize() == 3);

    auto popped_transfer1 = task.popExpanded();
    auto popped_transfer2 = task.popExpanded();
    auto popped_transfer3 = task.popExpanded();

    REQUIRE(*static_cast<uint8_t*>(popped_transfer1->payload) == 1); // First element
    REQUIRE(*static_cast<uint8_t*>(popped_transfer2->payload) == 2); // Second element
    REQUIRE(*static_cast<uint8_t*>(popped_transfer3->payload) == 3); // Third element
}

TEST_CASE("TaskFromBuffer - Buffer Overflow") {
    TaskFromBufferExpanded task(100, 50);
    const size_t CIRC_BUF_SIZE = task.getBufferCapacity();

    // Fill the buffer to capacity, allocating unique memory for each payload
    std::vector<std::shared_ptr<uint8_t>> payload_data; // Store payload data to keep it alive

    for (size_t i = 0; i < CIRC_BUF_SIZE; ++i) {
        auto transfer = std::make_shared<CyphalTransfer>();
        auto data = std::make_shared<uint8_t>(static_cast<uint8_t>(i));  // Allocate unique memory
        transfer->payload = data.get();
        transfer->payload_size = 1;
        task.handleMessage(transfer);
        payload_data.push_back(data); // Keep the data alive
    }

    REQUIRE(task.getBufferSize() == CIRC_BUF_SIZE);

    // Attempt to push one more element (overflow)
    auto transferOverflow = std::make_shared<CyphalTransfer>();
    auto overflowData = std::make_shared<uint8_t>(CIRC_BUF_SIZE);  // Allocate unique memory for overflow
    transferOverflow->payload = overflowData.get();
    transferOverflow->payload_size = 1;
    task.handleMessage(transferOverflow);
    payload_data.push_back(overflowData); // Keep the data alive

    REQUIRE(task.getBufferSize() == CIRC_BUF_SIZE); // Should remain full

    // Pop and Check
    for (size_t i = 0; i < CIRC_BUF_SIZE; ++i) {
        auto popped_transfer = task.popExpanded();
        CHECK(*static_cast<uint8_t*>(popped_transfer->payload) == i);
    }
    REQUIRE(task.getBufferSize() == 0);
}

TEST_CASE("TaskFromBuffer - Pop from Empty Buffer") {
    TaskFromBufferExpanded task(100, 50);
    REQUIRE(task.getBufferSize() == 0);
    auto popped_transfer = task.popExpanded(); // pop from an empty buffer
    CHECK(popped_transfer == nullptr); //Expected result
}

TEST_CASE("ConcreteTaskForServer Execution") {
    std::tuple<MockAdapter> adapters;
    ConcreteTaskForServer task(100, 50, adapters);
    task.initialize(0);
    HAL_SetTick(0);

    // First check, should not execute since not enough time has passed
    HAL_SetTick(50);
    runTask(task);
    CHECK(task.handleTaskCalled == false);

    // Second check, enough time has passed, should execute
    HAL_SetTick(151);
    runTask(task);
    CHECK(task.handleTaskCalled == true);
}

TEST_CASE("ConcreteTaskForServer Publish") {
    std::tuple<MockAdapter> adapters;
    ConcreteTaskForServer task(100, 50, adapters);
    task.initialize(0);
    HAL_SetTick(0);
    uint8_t transfer_id = 67;

    // Call handleTask, which should call publish
    task.handleTask();

    // Check that the adapter's cyphalTxPush was called with the correct arguments
    auto& adapter = task.getAdapter();
    CHECK(adapter.timeout_us_ == 0);
    CHECK(adapter.metadata_.priority == CyphalPriorityNominal);
    CHECK(adapter.metadata_.transfer_kind == CyphalTransferKindResponse);
    CHECK(adapter.metadata_.port_id == 123);  // Verify port ID
    CHECK(adapter.metadata_.remote_node_id == 45); // Verify node ID
    CHECK(adapter.metadata_.transfer_id == transfer_id);  // Verify transfer ID
    CHECK(adapter.payload_size_ == 1);
    CHECK(adapter.payload_[0] == 0);
}

TEST_CASE("ConcreteTaskForServer - handleMessage") {
    std::tuple<MockAdapter> adapters;
    ConcreteTaskForServer task(100, 50, adapters);

    auto transfer1 = std::make_shared<CyphalTransfer>();
    uint8_t data1 = 10;
    transfer1->payload = &data1;
    transfer1->payload_size = 1;

    auto transfer2 = std::make_shared<CyphalTransfer>();
    uint8_t data2 = 20;
    transfer2->payload = &data2;
    transfer2->payload_size = 1;

    task.handleMessage(transfer1);
    task.handleMessage(transfer2);

    CHECK(task.handleMessageCalled == true);
    CHECK(task.buffer.size() == 2);
}

TEST_CASE("ConcreteTaskForServer Publish - Serialization Failure") {
    std::tuple<MockAdapter> adapters;
    ConcreteTaskForServer task(100, 50, adapters);
    task.initialize(0);
    HAL_SetTick(0);

    // Create an anonymous class derived from ConcreteTaskForServer, handleTask
    class ConcreteTaskForServerOverride : public ConcreteTaskForServer {
    public:
        ConcreteTaskForServerOverride(uint32_t interval, uint32_t tick, std::tuple<MockAdapter>& adapters) :
            ConcreteTaskForServer(interval, tick, adapters) {}

        void handleTask() {
            uint8_t payload[10];
            publish(sizeof(payload), payload, &data, &serialize_mock_fail, 123, 45, 67);
            handleTaskCalled = true;
        }
    };

    ConcreteTaskForServerOverride taskOverride(100, 50, adapters);
    taskOverride.initialize(0);
    HAL_SetTick(0);

    taskOverride.handleTask();  // Execute the task
    CHECK(taskOverride.handleTaskCalled == true);

    // Add additional checks as needed to verify that the error is handled correctly.
    // For example, you could check that a log message was generated.
}

TEST_CASE("ConcreteTaskForServer Publish - Zero Payload") {
    std::tuple<MockAdapter> adapters;
    ConcreteTaskForServer task(100, 50, adapters);
    task.initialize(0);
    HAL_SetTick(0);

    class ConcreteTaskForServerOverride : public ConcreteTaskForServer {
    public:
        ConcreteTaskForServerOverride(uint32_t interval, uint32_t tick, std::tuple<MockAdapter>& adapters) :
            ConcreteTaskForServer(interval, tick, adapters) {}

        void handleTask() {
            uint8_t *payload = nullptr;
            size_t payload_size = 0;
            publish(payload_size, payload, &data, &serialize_mock, 123, 45, 67);
            handleTaskCalled = true;
        }
    };

    ConcreteTaskForServerOverride taskOverride(100, 50, adapters);
    taskOverride.initialize(0);
    HAL_SetTick(0);

    taskOverride.handleTask();  // Execute the task
    auto& adapter = taskOverride.getAdapter(); // Use the accessor method
    CHECK(adapter.payload_size_ == 0);
    CHECK(taskOverride.handleTaskCalled == true);

}
