#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <memory>
#include <tuple>
#include <vector>

#include "ServiceManager.hpp"
#include "SubscriptionManager.hpp"
#include "Task.hpp"
#include "TaskSubscribeNodePortList.hpp"
#include "cyphal.hpp"
#include "loopard_adapter.hpp"
#include "_4111Spyglass.h"
#include "uavcan/node/port/List_1_0.h"
#include "uavcan/file/List_0_2.h"

#ifdef __x86_64__
#include "mock_hal.h"
#endif

class DummyAdapter
{
public:
    DummyAdapter(int id) : id_(id), subscribe_count(0), unsubscribe_count(0), last_port_id(0) {}

    int8_t cyphalRxSubscribe(CyphalTransferKind /*transfer_kind*/, CyphalPortID port_id, size_t /*extent*/, CyphalMicrosecond /*timeout*/)
    {
        subscribe_count++;
        last_port_id = port_id;
        return 1;
    }

    int8_t cyphalRxUnsubscribe(CyphalTransferKind /*transfer_kind*/, CyphalPortID port_id)
    {
        unsubscribe_count++;
        last_port_id = port_id;
        return 1;
    }

    int id() const { return id_; }

private:
    int id_;

public:
    int subscribe_count;
    int unsubscribe_count;
    CyphalPortID last_port_id;
};

std::shared_ptr<CyphalTransfer> createNodePortListTransfer(const std::vector<CyphalPortID> &publishers,
                                                           const std::vector<CyphalPortID> &subscribers,
                                                           const std::vector<CyphalPortID> &clients,
                                                           const std::vector<CyphalPortID> &servers)
{
    uavcan_node_port_List_1_0 data = {};

    data.publishers.sparse_list.count = publishers.size();
    for (size_t i = 0; i < publishers.size(); ++i)
    {
        data.publishers.sparse_list.elements[i].value = publishers[i];
    }

    data.subscribers.sparse_list.count = subscribers.size();
    for (size_t i = 0; i < subscribers.size(); ++i)
    {
        data.subscribers.sparse_list.elements[i].value = subscribers[i];
    }

    for (const auto& port_id : clients)
    {
        nunavutSetBit(data.clients.mask_bitpacked_, sizeof(data.clients.mask_bitpacked_), port_id, true);
    }

    for (const auto& port_id : servers)
    {
        nunavutSetBit(data.servers.mask_bitpacked_, sizeof(data.servers.mask_bitpacked_), port_id, true);
    }

    size_t payload_size = uavcan_node_port_List_1_0_SERIALIZATION_BUFFER_SIZE_BYTES_;
    uint8_t payload[uavcan_node_port_List_1_0_SERIALIZATION_BUFFER_SIZE_BYTES_];
    int8_t result = uavcan_node_port_List_1_0_serialize_(&data, payload, &payload_size);

    CHECK(result >= 0);

    CyphalTransfer transfer = {};
    transfer.payload_size = payload_size;
    transfer.payload = new uint8_t[payload_size];
    memcpy(transfer.payload, payload, payload_size);

    transfer.metadata.port_id = uavcan_node_port_List_1_0_FIXED_PORT_ID_;
    transfer.metadata.transfer_kind = CyphalTransferKindMessage;
    transfer.metadata.remote_node_id = 123;

    return std::make_shared<CyphalTransfer>(transfer);
}

TEST_CASE("TaskSubscribeNodePortList: handleTask subscribes to ports in NodePortList")
{
    SubscriptionManager subscription_manager;
    DummyAdapter adapter1(1), adapter2(2);
    std::tuple<DummyAdapter &, DummyAdapter &> adapters(adapter1, adapter2);

    using TSubscribe = TaskSubscribeNodePortList<DummyAdapter &, DummyAdapter &>;

    ServiceManager sm{
        emplace_task<TSubscribe>(&subscription_manager, 100u, 0u, adapters)
    };

    std::vector<CyphalPortID> publishers = {_4111spyglass_sat_sensor_Magnetometer_0_1_PORT_ID_};
    std::vector<CyphalPortID> subscribers = {_4111spyglass_sat_sensor_GNSS_0_1_PORT_ID_};
    std::vector<CyphalPortID> clients = {uavcan_node_GetInfo_1_0_FIXED_PORT_ID_};
    std::vector<CyphalPortID> servers = {};
    std::shared_ptr<CyphalTransfer> transfer = createNodePortListTransfer(publishers, subscribers, clients, servers);

    // Route transfer through ServiceManager to the task's buffer
    sm.handleMessage(transfer);
    sm.getTask<TSubscribe>().handleTask();

    CHECK(adapter1.subscribe_count == 3);
    CHECK(adapter2.subscribe_count == 3);
    CHECK(adapter1.last_port_id == uavcan_node_GetInfo_1_0_FIXED_PORT_ID_);
    CHECK(adapter2.last_port_id == uavcan_node_GetInfo_1_0_FIXED_PORT_ID_);

    delete[] reinterpret_cast<uint8_t*>(transfer->payload);
}

TEST_CASE("TaskSubscribeNodePortList: compile-time kNodePorts and subscribeAll work correctly")
{
    SubscriptionManager subscription_manager;
    DummyAdapter adapter1(1), adapter2(2);
    std::tuple<DummyAdapter &, DummyAdapter &> adapters(adapter1, adapter2);

    using TSubscribe = TaskSubscribeNodePortList<DummyAdapter &, DummyAdapter &>;

    ServiceManager sm{
        emplace_task<TSubscribe>(&subscription_manager, 100u, 0u, adapters)
    };

    static_assert(HasSubscriptions<TSubscribe>);
    static_assert(decltype(sm)::kNodePorts.subscriptions.size() == 1);
    CHECK(containsPort(decltype(sm)::kNodePorts.subscriptions, uavcan_node_port_List_1_0_FIXED_PORT_ID_));

    subscription_manager.subscribeAll(sm, adapters);

    CHECK(subscription_manager.getSubscriptions().size() == 1);
    CHECK(adapter1.subscribe_count == 1);
    CHECK(adapter2.subscribe_count == 1);
    CHECK(adapter1.last_port_id == uavcan_node_port_List_1_0_FIXED_PORT_ID_);
    CHECK(adapter2.last_port_id == uavcan_node_port_List_1_0_FIXED_PORT_ID_);
}

TEST_CASE("TaskSubscribeNodePortList: handleTask subscribes to client and server ports in NodePortList")
{
    SubscriptionManager subscription_manager;
    DummyAdapter adapter1(1), adapter2(2);
    std::tuple<DummyAdapter &, DummyAdapter &> adapters(adapter1, adapter2);

    using TSubscribe = TaskSubscribeNodePortList<DummyAdapter &, DummyAdapter &>;

    ServiceManager sm{
        emplace_task<TSubscribe>(&subscription_manager, 100u, 0u, adapters)
    };

    std::vector<CyphalPortID> publishers = {};
    std::vector<CyphalPortID> subscribers = {};
    std::vector<CyphalPortID> clients = {uavcan_node_GetInfo_1_0_FIXED_PORT_ID_};
    std::vector<CyphalPortID> servers = {uavcan_file_List_0_2_FIXED_PORT_ID_}; // not in CYPHAL_RESPONSES

    std::shared_ptr<CyphalTransfer> transfer = createNodePortListTransfer(publishers, subscribers, clients, servers);

    sm.handleMessage(transfer);
    sm.getTask<TSubscribe>().handleTask();

    CHECK(adapter1.subscribe_count == 1);
    CHECK(adapter2.subscribe_count == 1);
    CHECK(adapter1.last_port_id == uavcan_node_GetInfo_1_0_FIXED_PORT_ID_);
    CHECK(adapter2.last_port_id == uavcan_node_GetInfo_1_0_FIXED_PORT_ID_);

    delete[] reinterpret_cast<uint8_t*>(transfer->payload);
}