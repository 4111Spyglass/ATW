#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"
#include "TaskSendNodePortList.hpp"
#include "Task.hpp"
#include "cyphal.hpp"
#include <tuple>
#include <memory>
#include "loopard_adapter.hpp"
#include "canard_adapter.hpp"
#include "SubscriptionManager.hpp"
#include "ServiceManager.hpp"
#include "TaskCheckMemory.hpp"
#include "TaskBlinkLED.hpp"
#include "TaskSendHeartBeat.hpp"
#include "TaskSendNodePortList.hpp"
#include "TaskSubscribeNodePortList.hpp"
#include "cyphal_subscriptions.hpp"
#include "nunavut/support/serialization.h"
#include "HeapAllocation.hpp"

#ifdef __x86_64__
#include "mock_hal.h"  // Include the mock HAL header
#endif

using Heap = HeapAllocation<>;
using TaskAlloc = SafeAllocator<TaskSendHeartBeat<Cyphal<LoopardAdapter>, Cyphal<LoopardAdapter>>,Heap>;

static constexpr uint32_t GPIOC_BASE = static_cast<uint32_t>(0xDEADBEEF); // value irrelevant for mock 

GPIO_TypeDef GPIOx;

using LEDPin  = GpioPin<GPIOC_BASE, GPIO_PIN_5>;
using TBlink = TaskBlinkLED<LEDPin>;

TEST_CASE("TaskSendNodePortList: handleTask publishes NodePortList")
{
    // Set up mock environment
    set_current_tick(10240); // Use the mock HAL tick function

    constexpr CyphalNodeID id1 = 11;
    constexpr CyphalNodeID id2 = 12;

    Heap::initialize();

    // Create adapters
    LoopardAdapter loopard1, loopard2;
    loopard1.memory_allocate = Heap::loopardMemoryAllocate;
    loopard1.memory_free = Heap::loopardMemoryDeallocate;
    loopard2.memory_allocate = Heap::loopardMemoryAllocate;
    loopard2.memory_free = Heap::loopardMemoryDeallocate;
    Cyphal<LoopardAdapter> loopard_cyphal1(&loopard1), loopard_cyphal2(&loopard2);
    loopard_cyphal1.setNodeID(id1);
    loopard_cyphal2.setNodeID(id2);

    std::tuple<Cyphal<LoopardAdapter>, Cyphal<LoopardAdapter>> adapters(loopard_cyphal1, loopard_cyphal2);

    ServiceManager sm{
        emplace_task<TaskSendHeartBeat<Cyphal<LoopardAdapter>, Cyphal<LoopardAdapter>>>(1000u, 0u, static_cast<CyphalTransferID>(0), adapters),
        emplace_task<TaskSendNodePortList<Cyphal<LoopardAdapter>, Cyphal<LoopardAdapter>>>(1000u, 0u, static_cast<CyphalTransferID>(0), adapters)
    };
    
    sm.getTask<TaskSendNodePortList<Cyphal<LoopardAdapter>, Cyphal<LoopardAdapter>>>().handleTask();

    // Check that a NodePortList message was published on both adapters
    REQUIRE(loopard1.buffer.size() == 1);
    REQUIRE(loopard2.buffer.size() == 1);

    // Verify the content of the published message on the first adapter
    CyphalTransfer transfer1 = loopard1.buffer.pop();
    REQUIRE(transfer1.metadata.port_id == uavcan_node_port_List_1_0_FIXED_PORT_ID_);
    REQUIRE(transfer1.metadata.transfer_kind == CyphalTransferKindMessage);
    REQUIRE(transfer1.metadata.remote_node_id == id1);
    REQUIRE(transfer1.payload_size <= uavcan_node_port_List_1_0_SERIALIZATION_BUFFER_SIZE_BYTES_);

    uavcan_node_port_List_1_0 received_port_list1;
    size_t deserialized_size1 = transfer1.payload_size;
    int8_t deserialization_result1 = uavcan_node_port_List_1_0_deserialize_(&received_port_list1, static_cast<const uint8_t *>(transfer1.payload), &deserialized_size1);

    REQUIRE(deserialization_result1 >= 0);
    REQUIRE(received_port_list1.publishers.sparse_list.count == 2);
    REQUIRE(received_port_list1.subscribers.sparse_list.count == 0);

    // The first publisher should be Heartbeat
    REQUIRE(received_port_list1.publishers.sparse_list.elements[0].value == uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_);
    REQUIRE(received_port_list1.publishers.sparse_list.elements[1].value == uavcan_node_port_List_1_0_FIXED_PORT_ID_);

    Heap::loopardMemoryDeallocate(transfer1.payload);

    // Verify the content of the published message on the second adapter (similar to first adapter)
    CyphalTransfer transfer2 = loopard2.buffer.pop();
    REQUIRE(transfer2.metadata.port_id == uavcan_node_port_List_1_0_FIXED_PORT_ID_);
    REQUIRE(transfer2.metadata.transfer_kind == CyphalTransferKindMessage);
    REQUIRE(transfer2.metadata.remote_node_id == id2);
    REQUIRE(transfer2.payload_size <= uavcan_node_port_List_1_0_SERIALIZATION_BUFFER_SIZE_BYTES_);

    uavcan_node_port_List_1_0 received_port_list2;
    size_t deserialized_size2 = transfer2.payload_size;
    int8_t deserialization_result2 = uavcan_node_port_List_1_0_deserialize_(&received_port_list2, static_cast<const uint8_t *>(transfer2.payload), &deserialized_size2);

    REQUIRE(deserialization_result2 >= 0);
    REQUIRE(received_port_list2.publishers.sparse_list.count == 2);
    REQUIRE(received_port_list2.subscribers.sparse_list.count == 0); // Expecting one subscriber

    // The first publisher should be Heartbeat
    REQUIRE(received_port_list2.publishers.sparse_list.elements[0].value == uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_);
    REQUIRE(received_port_list2.publishers.sparse_list.elements[1].value == uavcan_node_port_List_1_0_FIXED_PORT_ID_);
    Heap::loopardMemoryDeallocate(transfer2.payload);
}

TEST_CASE("TaskSendNodePortList: main loop snippet")
{
    constexpr CyphalNodeID cyphal_node_id = 11;

    Heap::initialize();
    
    LoopardAdapter loopard_adapter;
    loopard_adapter.memory_allocate = Heap::loopardMemoryAllocate;
    loopard_adapter.memory_free = Heap::loopardMemoryDeallocate;
    Cyphal<LoopardAdapter> loopard_cyphal(&loopard_adapter);
    loopard_cyphal.setNodeID(cyphal_node_id);

    std::tuple<Cyphal<LoopardAdapter>> adapters(loopard_cyphal);

    SubscriptionManager subscription_manager;

    ServiceManager sm{
        emplace_task<TaskSendHeartBeat<Cyphal<LoopardAdapter>>>(1000u, 100u, static_cast<CyphalTransferID>(0), adapters),
        emplace_task<TaskSendNodePortList<Cyphal<LoopardAdapter>>>(10000u, 100u, static_cast<CyphalTransferID>(0), adapters),
        emplace_task<TaskSubscribeNodePortList<Cyphal<LoopardAdapter>>>(&subscription_manager, 10000u, 100u, adapters),
        emplace_task<TBlink>(1000u, 100u),
        emplace_task<TaskCheckMemory>(Heap::getO1Heap(), 100u, 50u)
    };

    using Mgr = decltype(sm);
    REQUIRE(Mgr::kNodePorts.subscriptions.size() == 1);
    CHECK(containsPort(Mgr::kNodePorts.subscriptions, uavcan_node_port_List_1_0_FIXED_PORT_ID_));
    REQUIRE(Mgr::kNodePorts.publications.size() == 2);
    CHECK(containsPort(Mgr::kNodePorts.publications, uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_));
    CHECK(containsPort(Mgr::kNodePorts.publications, uavcan_node_port_List_1_0_FIXED_PORT_ID_));
}

TEST_CASE("TaskSendNodePortList: serialize deserialize Loopard")
{
    constexpr CyphalNodeID cyphal_node_id = 11;

    Heap::initialize();

    LoopardAdapter loopard_adapter;
    loopard_adapter.memory_allocate = Heap::loopardMemoryAllocate;
    loopard_adapter.memory_free = Heap::loopardMemoryDeallocate;
    Cyphal<LoopardAdapter> loopard_cyphal(&loopard_adapter);
    loopard_cyphal.setNodeID(cyphal_node_id);

    std::tuple<Cyphal<LoopardAdapter>> adapters(loopard_cyphal);

    static constexpr std::array<CyphalPortID, 3> subs{1000, 1001, 1002};
    static constexpr std::array<CyphalPortID, 3> pubs{2000, 2001, 2002};
    static constexpr std::array<CyphalPortID, 3> clis{100, 101, 102};
    static constexpr std::array<CyphalPortID, 3> srvs{200, 201, 202};

    NodePortView ports{subs, pubs, clis, srvs};
    TaskSendNodePortList<Cyphal<LoopardAdapter>> task(ports, 10000u, 100u, 0, adapters);
    task.handleTask();

    CyphalTransfer transfer = {};
    size_t payload_size = 0;
    CHECK(loopard_cyphal.cyphalRxReceive(nullptr, &payload_size, &transfer) == 1);
    CHECK(transfer.payload_size <= uavcan_node_port_List_1_0_SERIALIZATION_BUFFER_SIZE_BYTES_);
    CHECK(transfer.payload_size == 160);
    CHECK(transfer.metadata.port_id <= uavcan_node_port_List_1_0_FIXED_PORT_ID_);

    uavcan_node_port_List_1_0 data;
    REQUIRE(uavcan_node_port_List_1_0_deserialize_(&data, static_cast<const uint8_t *>(transfer.payload), &transfer.payload_size) == 0);

    CHECK(data.publishers.sparse_list.count == 3);
    CHECK(data.subscribers.sparse_list.count == 3);
    CHECK(data.subscribers.sparse_list.elements[0].value == 1000);
    CHECK(data.subscribers.sparse_list.elements[1].value == 1001);
    CHECK(data.subscribers.sparse_list.elements[2].value == 1002);
    CHECK(data.publishers.sparse_list.count == 3);
    CHECK(data.publishers.sparse_list.elements[0].value == 2000);
    CHECK(data.publishers.sparse_list.elements[1].value == 2001);
    CHECK(data.publishers.sparse_list.elements[2].value == 2002);

    for(size_t i = 0; i < 512; ++i)
    {
        CHECK(nunavutGetBit(data.clients.mask_bitpacked_, sizeof(data.clients.mask_bitpacked_), i) == (i>=100 && i<=102));
        CHECK(nunavutGetBit(data.servers.mask_bitpacked_, sizeof(data.servers.mask_bitpacked_), i) == (i>=200 && i<=202));
    }
}

TEST_CASE("TaskSendNodePortList: nunavut serialize deserialize SparseList")
{
    uavcan_node_port_List_1_0 data1, data2;

    uavcan_node_port_SubjectIDList_1_0_select_sparse_list_(&data1.subscribers);
    data1.subscribers.sparse_list.elements[0].value = 1000;
    data1.subscribers.sparse_list.elements[1].value = 1001;
    data1.subscribers.sparse_list.elements[2].value = 1002;
    data1.subscribers.sparse_list.count = 3;

    uavcan_node_port_SubjectIDList_1_0_select_sparse_list_(&data1.publishers);
    data1.publishers.sparse_list.elements[0].value = 2000;
    data1.publishers.sparse_list.elements[1].value = 2001;
    data1.publishers.sparse_list.elements[2].value = 2002;
    data1.publishers.sparse_list.count = 3;

    memset(data1.servers.mask_bitpacked_, 0, 64);
    memset(data1.clients.mask_bitpacked_, 0, 64);

    constexpr size_t PAYLOAD_SIZE = uavcan_node_port_List_1_0_SERIALIZATION_BUFFER_SIZE_BYTES_;
    size_t payload_size1 = PAYLOAD_SIZE;
    uint8_t payload[PAYLOAD_SIZE];
    uavcan_node_port_List_1_0_serialize_(&data1, payload, &payload_size1);
    CHECK(payload_size1 <= PAYLOAD_SIZE);

    size_t payload_size2 = PAYLOAD_SIZE;
    int8_t result = uavcan_node_port_List_1_0_deserialize_(&data2, payload, &payload_size2);
    CHECK(result == 0);
    CHECK(payload_size2 <= PAYLOAD_SIZE);

    CHECK(payload_size1 == payload_size2);

    CHECK(data1.publishers.sparse_list.count == data2.publishers.sparse_list.count);
    CHECK(data1.subscribers.sparse_list.count == data2.subscribers.sparse_list.count);
    CHECK(data1.publishers.sparse_list.elements[0].value == data2.publishers.sparse_list.elements[0].value);
    CHECK(data1.publishers.sparse_list.elements[1].value == data2.publishers.sparse_list.elements[1].value);
    CHECK(data1.publishers.sparse_list.elements[2].value == data2.publishers.sparse_list.elements[2].value);
    CHECK(data1.subscribers.sparse_list.elements[0].value == data2.subscribers.sparse_list.elements[0].value);
    CHECK(data1.subscribers.sparse_list.elements[1].value == data2.subscribers.sparse_list.elements[1].value);
    CHECK(data1.subscribers.sparse_list.elements[2].value == data2.subscribers.sparse_list.elements[2].value);
    CHECK(data1.servers.mask_bitpacked_[0] == data2.servers.mask_bitpacked_[0]);
    CHECK(data1.servers.mask_bitpacked_[1] == data2.servers.mask_bitpacked_[1]);
    CHECK(data1.servers.mask_bitpacked_[2] == data2.servers.mask_bitpacked_[2]);
    CHECK(data1.clients.mask_bitpacked_[0] == data2.clients.mask_bitpacked_[0]);
    CHECK(data1.clients.mask_bitpacked_[1] == data2.clients.mask_bitpacked_[1]);
    CHECK(data1.clients.mask_bitpacked_[2] == data2.clients.mask_bitpacked_[2]);
}

TEST_CASE("TaskSendNodePortList: nunavut serialize deserialize MaskedList")
{
    uavcan_node_port_List_1_0 data1, data2;

    uavcan_node_port_SubjectIDList_1_0_select_mask_(&data1.subscribers);
    data1.subscribers.mask_bitpacked_[0] = 100;
    data1.subscribers.mask_bitpacked_[1] = 101;
    data1.subscribers.mask_bitpacked_[2] = 102;

    uavcan_node_port_SubjectIDList_1_0_select_mask_(&data1.publishers);
    data1.publishers.mask_bitpacked_[0] = 200;
    data1.publishers.mask_bitpacked_[1] = 201;
    data1.publishers.mask_bitpacked_[2] = 202;

    memset(data1.servers.mask_bitpacked_, 0x0f, 64);
    memset(data1.clients.mask_bitpacked_, 0xf0, 64);

    constexpr size_t PAYLOAD_SIZE = uavcan_node_port_List_1_0_SERIALIZATION_BUFFER_SIZE_BYTES_;
    size_t payload_size1 = PAYLOAD_SIZE;
    uint8_t payload[PAYLOAD_SIZE];
    uavcan_node_port_List_1_0_serialize_(&data1, payload, &payload_size1);
    CHECK(payload_size1 <= PAYLOAD_SIZE);

    size_t payload_size2 = PAYLOAD_SIZE;
    int8_t result = uavcan_node_port_List_1_0_deserialize_(&data2, payload, &payload_size2);
    CHECK(result == 0);
    CHECK(payload_size2 <= PAYLOAD_SIZE);

    CHECK(payload_size1 == payload_size2);

    CHECK(data1.publishers.mask_bitpacked_[0] == data2.publishers.mask_bitpacked_[0]);
    CHECK(data1.publishers.mask_bitpacked_[1] == data2.publishers.mask_bitpacked_[1]);
    CHECK(data1.publishers.mask_bitpacked_[2] == data2.publishers.mask_bitpacked_[2]);
    CHECK(data1.subscribers.mask_bitpacked_[0] == data2.subscribers.mask_bitpacked_[0]);
    CHECK(data1.subscribers.mask_bitpacked_[1] == data2.subscribers.mask_bitpacked_[1]);
    CHECK(data1.subscribers.mask_bitpacked_[2] == data2.subscribers.mask_bitpacked_[2]);
    CHECK(data1.servers.mask_bitpacked_[0] == data2.servers.mask_bitpacked_[0]);
    CHECK(data1.servers.mask_bitpacked_[1] == data2.servers.mask_bitpacked_[1]);
    CHECK(data1.servers.mask_bitpacked_[2] == data2.servers.mask_bitpacked_[2]);
    CHECK(data1.clients.mask_bitpacked_[0] == data2.clients.mask_bitpacked_[0]);
    CHECK(data1.clients.mask_bitpacked_[1] == data2.clients.mask_bitpacked_[1]);
    CHECK(data1.clients.mask_bitpacked_[2] == data2.clients.mask_bitpacked_[2]);
}

// Pure periodic task (no Cyphal ports)
class TestPureTask : public Task
{
public:
    TestPureTask(uint32_t interval, uint32_t shift) : Task(interval, shift) {}

    int run_count = 0;

    void handleTask() { ++run_count; }
};

// Message subscriber task
class TestSubTask : public TaskFromBuffer<CyphalBuffer8>
{
public:
    static constexpr std::array<CyphalPortID, 1> subscriptions{
        uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_
    };

    TestSubTask(uint32_t interval, uint32_t shift) : TaskFromBuffer<CyphalBuffer8>(interval, shift) {}

    int run_count = 0;
    int rx_count = 0;
    CyphalPortID last_rx_port = 0;

    void handleTask()
    {
        ++run_count;
        while (!buffer_.is_empty())
        {
            auto t = buffer_.pop();
            ++rx_count;
            last_rx_port = t->metadata.port_id;
        }
    }
};

// message publication task
class TestPubTask : public TaskWithPublication<>
{
public:
    static constexpr std::array<CyphalPortID, 1> publications{
        uavcan_diagnostic_Record_1_1_FIXED_PORT_ID_
    };

    TestPubTask(uint32_t interval, uint32_t shift)
        : TaskWithPublication<>(interval, shift, static_cast<CyphalTransferID>(0), empty_adapters) {}

    int run_count = 0;

    void handleTask() { ++run_count; }

private:
    inline static std::tuple<> empty_adapters{};
};

// server task
class TestServerTask : public TaskForServer<CyphalBuffer8>
{
public:
    static constexpr std::array<CyphalPortID, 1> servers{
        uavcan_node_GetInfo_1_0_FIXED_PORT_ID_
    };

    TestServerTask(uint32_t interval, uint32_t shift)
        : TaskForServer<CyphalBuffer8>(interval, shift, empty_adapters) {}

    int rx_count = 0;

    void handleTask()
    {
        while (!buffer_.is_empty())
        {
            (void)buffer_.pop();
            ++rx_count;
        }
    }

private:
    inline static std::tuple<> empty_adapters{};
};

// client task
class TestClientTask : public TaskForClient<CyphalBuffer8>
{
public:
    static constexpr std::array<CyphalPortID, 1> clients{
        uavcan_node_GetInfo_1_0_FIXED_PORT_ID_
    };

    TestClientTask(uint32_t interval, uint32_t shift)
        : TaskForClient<CyphalBuffer8>(interval, shift,
                                       static_cast<CyphalNodeID>(0),
                                       static_cast<CyphalTransferID>(0),
                                       empty_adapters) {}

    int rx_count = 0;

    void handleTask()
    {
        while (!buffer_.is_empty())
        {
            (void)buffer_.pop();
            ++rx_count;
        }
    }

private:
    inline static std::tuple<> empty_adapters{};
};

TEST_CASE("ServiceManager: TaskSendNodePortList publishes kNodePorts via LoopardAdapter")
{
    constexpr CyphalNodeID cyphal_node_id = 11;

    Heap::initialize();

    LoopardAdapter loopard_adapter;
    loopard_adapter.memory_allocate = Heap::loopardMemoryAllocate;
    loopard_adapter.memory_free = Heap::loopardMemoryDeallocate;
    Cyphal<LoopardAdapter> loopard_cyphal(&loopard_adapter);
    loopard_cyphal.setNodeID(cyphal_node_id);

    std::tuple<Cyphal<LoopardAdapter>> adapters(loopard_cyphal);

    ServiceManager sm{
        emplace_task<TestPureTask>(0u, 0u),
        emplace_task<TestSubTask>(0u, 0u),
        emplace_task<TestServerTask>(0u, 0u),
        emplace_task<TestClientTask>(0u, 0u),
        emplace_task<TaskSendNodePortList<Cyphal<LoopardAdapter>>>(0u, 0u, static_cast<CyphalTransferID>(0), adapters)
    };

    static_assert(NeedsNodePorts<TaskSendNodePortList<Cyphal<LoopardAdapter>>>,
              "TaskSendNodePortList does not satisfy NeedsNodePorts");
    static_assert(decltype(sm)::kNodePorts.subscriptions.size() == 1,
              "kNodePorts did not collect TestSubTask::subscriptions");
    
    sm.initializeServices(HAL_GetTick());
    sm.handleServices();

    // Pop the published transfer from LoopardAdapter
    CyphalTransfer rx{};
    REQUIRE(std::get<0>(adapters).cyphalRxReceive(nullptr, nullptr, &rx) >= 1);
    CHECK(rx.metadata.port_id == uavcan_node_port_List_1_0_FIXED_PORT_ID_);
    CHECK(rx.metadata.transfer_kind == CyphalTransferKindMessage);

    // Deserialize and verify all 4 lists match kNodePorts
    uavcan_node_port_List_1_0 decoded{};
    size_t rx_size = rx.payload_size;
    REQUIRE(uavcan_node_port_List_1_0_deserialize_(&decoded, static_cast<const uint8_t*>(rx.payload), &rx_size) == 0);

    REQUIRE(decoded.subscribers.sparse_list.count == 1);
    CHECK(decoded.subscribers.sparse_list.elements[0].value == uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_);

    REQUIRE(decoded.publishers.sparse_list.count == 1);
    CHECK(decoded.publishers.sparse_list.elements[0].value == uavcan_node_port_List_1_0_FIXED_PORT_ID_);

    CHECK(nunavutGetBit(decoded.servers.mask_bitpacked_, sizeof(decoded.servers.mask_bitpacked_), uavcan_node_GetInfo_1_0_FIXED_PORT_ID_));
    CHECK(nunavutGetBit(decoded.clients.mask_bitpacked_, sizeof(decoded.clients.mask_bitpacked_), uavcan_node_GetInfo_1_0_FIXED_PORT_ID_));

    loopard_adapter.memory_free(rx.payload);
}