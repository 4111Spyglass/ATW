#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <array>
#include <memory>
#include <tuple>
#include <vector>

#include "ServiceManager.hpp"
#include "SubscriptionManager.hpp"
#include "Task.hpp"
#include "cyphal.hpp"
#include "cyphal_subscriptions.hpp"
#include "mock_hal.h"

// Mock HAL for testing
namespace mock_hal {
    uint32_t tick = 0;
    uint32_t HAL_GetTick() { return tick; }
    void HAL_SetTick(uint32_t t) { tick = t; }
}

// Mock Cyphal Adapter for testing
class MockCyphalAdapter {
public:
    int8_t cyphalTxPush(CyphalMicrosecond, const CyphalTransferMetadata *metadata, size_t size, const uint8_t *data) {
        last_tx_metadata = *metadata;
        last_tx_data.assign(data, data + size);
        return 1;
    }
    int8_t cyphalRxSubscribe(CyphalTransferKind transfer_kind, CyphalPortID port_id, size_t extent, CyphalMicrosecond timeout) {
        (void)transfer_kind;
        (void)port_id;
        (void)extent;
        (void)timeout;
        return 1;
    }
    int8_t cyphalRxUnsubscribe(CyphalTransferKind transfer_kind, CyphalPortID port_id) {
        (void)transfer_kind;
        (void)port_id;
        return 1;
    }

    CyphalTransferMetadata last_tx_metadata{};
    std::vector<uint8_t> last_tx_data{};
};

// Mock TaskFromBuffer implementation
template <CyphalPortID PortID>
class MockTaskFromBuffer : public TaskFromBuffer<CyphalBuffer4> {
public:
    static constexpr std::array<CyphalPortID, 1> subscriptions{PortID};

    MockTaskFromBuffer(uint32_t interval, uint32_t tick) : TaskFromBuffer(interval, tick) {}

    void handleMessage(std::shared_ptr<CyphalTransfer> /*transfer*/) {}

protected:
    void handleTask() {}
};

// Mock TaskForServer implementation
template <CyphalPortID PortID>
class MockTaskForServer : public TaskForServer<CyphalBuffer4, MockCyphalAdapter> {
public:
    static constexpr std::array<CyphalPortID, 1> servers{PortID};

    MockTaskForServer(uint32_t interval, uint32_t tick, std::tuple<MockCyphalAdapter>& adapters)
        : TaskForServer(interval, tick, adapters) {}

protected:
    void handleTask() {}
};

// Mock TaskForClient implementation
template <CyphalPortID PortID>
class MockTaskForClient : public TaskForClient<CyphalBuffer4, MockCyphalAdapter> {
public:
    static constexpr std::array<CyphalPortID, 1> clients{PortID};

    MockTaskForClient(uint32_t interval, uint32_t tick, CyphalNodeID server_node_id, CyphalTransferID transfer_id, std::tuple<MockCyphalAdapter>& adapters)
        : TaskForClient(interval, tick, server_node_id, transfer_id, adapters) {}

    void handleTask() {}

protected:
    void handleMessage(std::shared_ptr<CyphalTransfer> /*transfer*/) {}
};

TEST_CASE("TaskFromBuffer Registration and Subscription") {
    constexpr uint32_t interval = 100;
    constexpr uint32_t tick = 0;
    constexpr CyphalPortID port_id = uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_;

    const CyphalSubscription* subscription = findMessageByPortIdRuntime(port_id);
    REQUIRE(subscription != nullptr);

    MockCyphalAdapter adapter;
    std::tuple<MockCyphalAdapter> adapters(adapter);

    ServiceManager service_manager{
        emplace_task<MockTaskFromBuffer<port_id>>(interval, tick)
    };

    using Mgr = decltype(service_manager);
    REQUIRE(Mgr::taskCount() == 1);
    REQUIRE(Mgr::kNodePorts.subscriptions.size() == 1);
    REQUIRE(Mgr::kNodePorts.publications.empty());
    REQUIRE(Mgr::kNodePorts.servers.empty());
    REQUIRE(Mgr::kNodePorts.clients.empty());
    REQUIRE(Mgr::kNodePorts.subscriptions[0] == port_id);

    SubscriptionManager subscription_manager;
    REQUIRE(subscription_manager.getSubscriptions().size() == 0);
    subscription_manager.subscribeAll(service_manager, adapters);

    REQUIRE(subscription_manager.getSubscriptions().size() == 1);
    REQUIRE(subscription_manager.getSubscriptions()[0]->port_id == subscription->port_id);
    REQUIRE(subscription_manager.getSubscriptions()[0]->extent == subscription->extent);
    REQUIRE(subscription_manager.getSubscriptions()[0]->transfer_kind == subscription->transfer_kind);
    REQUIRE(subscription_manager.getSubscriptions()[0] == subscription);
}

TEST_CASE("uavcan_node_GetInfo_1_0_FIXED_PORT_ID_ sanity check")
{
    constexpr CyphalPortID port_id = uavcan_node_GetInfo_1_0_FIXED_PORT_ID_;
    REQUIRE(findRequestByPortIdRuntime(port_id) != findResponseByPortIdRuntime(port_id));
}

TEST_CASE("TaskForServer Registration and Subscription") {
    constexpr uint32_t interval = 50;
    constexpr uint32_t tick = 0;
    constexpr CyphalPortID port_id = uavcan_node_GetInfo_1_0_FIXED_PORT_ID_;

    const CyphalSubscription* subscription = findRequestByPortIdRuntime(port_id);
    REQUIRE(subscription != nullptr);
    REQUIRE(subscription != findResponseByPortIdRuntime(port_id));

    MockCyphalAdapter adapter;
    std::tuple<MockCyphalAdapter> adapters(adapter);

    ServiceManager service_manager{
        emplace_task<MockTaskForServer<port_id>>(interval, tick, adapters)
    };

    using Mgr = decltype(service_manager);
    REQUIRE(Mgr::taskCount() == 1);
    REQUIRE(Mgr::kNodePorts.subscriptions.empty());
    REQUIRE(Mgr::kNodePorts.publications.empty());
    REQUIRE(Mgr::kNodePorts.servers.size() == 1);
    REQUIRE(Mgr::kNodePorts.clients.empty());
    REQUIRE(Mgr::kNodePorts.servers[0] == port_id);

    SubscriptionManager subscription_manager;
    REQUIRE(subscription_manager.getSubscriptions().size() == 0);
    subscription_manager.subscribeAll(service_manager, adapters);

    REQUIRE(subscription_manager.getSubscriptions().size() == 1);
    REQUIRE(subscription_manager.getSubscriptions()[0]->port_id == subscription->port_id);
    REQUIRE(subscription_manager.getSubscriptions()[0]->extent == subscription->extent);
    REQUIRE(subscription_manager.getSubscriptions()[0]->transfer_kind == subscription->transfer_kind);
    REQUIRE(subscription_manager.getSubscriptions()[0] == subscription);
}

TEST_CASE("TaskForClient Registration and Subscription") {
    constexpr uint32_t interval = 75;
    constexpr uint32_t tick = 0;
    constexpr CyphalPortID port_id = uavcan_node_GetInfo_1_0_FIXED_PORT_ID_;
    constexpr CyphalNodeID server_node_id = 1;
    constexpr CyphalTransferID transfer_id = 0;

    const CyphalSubscription* subscription = findResponseByPortIdRuntime(port_id);
    REQUIRE(subscription != nullptr);
    REQUIRE(subscription != findRequestByPortIdRuntime(port_id));

    MockCyphalAdapter adapter;
    std::tuple<MockCyphalAdapter> adapters(adapter);

    ServiceManager service_manager{
        emplace_task<MockTaskForClient<port_id>>(interval, tick, server_node_id, transfer_id, adapters)
    };

    using Mgr = decltype(service_manager);
    REQUIRE(Mgr::taskCount() == 1);
    REQUIRE(Mgr::kNodePorts.subscriptions.empty());
    REQUIRE(Mgr::kNodePorts.publications.empty());
    REQUIRE(Mgr::kNodePorts.servers.empty());
    REQUIRE(Mgr::kNodePorts.clients.size() == 1);
    REQUIRE(Mgr::kNodePorts.clients[0] == port_id);

    SubscriptionManager subscription_manager;
    REQUIRE(subscription_manager.getSubscriptions().size() == 0);
    subscription_manager.subscribeAll(service_manager, adapters);

    REQUIRE(subscription_manager.getSubscriptions().size() == 1);
    REQUIRE(subscription_manager.getSubscriptions()[0]->port_id == subscription->port_id);
    REQUIRE(subscription_manager.getSubscriptions()[0]->extent == subscription->extent);
    REQUIRE(subscription_manager.getSubscriptions()[0]->transfer_kind == subscription->transfer_kind);
    REQUIRE(subscription_manager.getSubscriptions()[0] == subscription);
}