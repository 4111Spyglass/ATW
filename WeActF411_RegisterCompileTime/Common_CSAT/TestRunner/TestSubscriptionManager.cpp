#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "ServiceManager.hpp"
#include "SubscriptionManager.hpp"
#include "cyphal.hpp"
#include "cyphal_subscriptions.hpp"
#include <memory>
#include <iostream>
#include <tuple>
#include <vector>

// Define a dummy adapter type (replace with your actual adapter)
class DummyAdapter
{
public:
    DummyAdapter(int value) : value_(value), cyphalRxSubscribeCallCount(0), cyphalRxUnsubscribeCallCount(0), lastTransferKind(CyphalTransferKind::CyphalTransferKindMessage), lastPortID(0), lastExtent(0), lastTimeout(0) {}
    int getValue() const { return value_; }
    
    int8_t cyphalRxSubscribe(const CyphalTransferKind transfer_kind,
                             const CyphalPortID port_id,
                             const size_t extent,
                             const CyphalMicrosecond transfer_id_timeout_usec)
    {
        cyphalRxSubscribeCallCount++;
        lastTransferKind = transfer_kind;
        lastPortID = port_id;
        lastExtent = extent;
        lastTimeout = transfer_id_timeout_usec;
        return 1; // Dummy implementation
    }

    int8_t cyphalRxUnsubscribe(const CyphalTransferKind transfer_kind,
                               const CyphalPortID port_id)
    {
        cyphalRxUnsubscribeCallCount++;
        lastTransferKind = transfer_kind;
        lastPortID = port_id;
        lastExtent = 0;
        lastTimeout = 0;
        return 1; // Dummy implementation
    }

    void resetCounts() {
        cyphalRxSubscribeCallCount = 0;
        cyphalRxUnsubscribeCallCount = 0;
        lastTransferKind = CyphalTransferKind::CyphalTransferKindMessage;
        lastPortID = 0;
        lastExtent = 0;
        lastTimeout = 0;
    }

private:
    int value_;

public:
    int cyphalRxSubscribeCallCount;
    int cyphalRxUnsubscribeCallCount;
    CyphalTransferKind lastTransferKind;
    CyphalPortID lastPortID;
    size_t lastExtent;
    CyphalMicrosecond lastTimeout;

};

// Helper function to create adapters
template <typename... Ts>
auto createAdapters(Ts&... adapters) {
    return std::tuple<Ts&...>(adapters...);
}

TEST_CASE("SubscriptionManager: Subscribe and Unsubscribe Single Message Port")
{
    SubscriptionManager manager;
    DummyAdapter adapter1(42), adapter2(43);
    auto adapters = createAdapters(adapter1, adapter2);
    const CyphalPortID port_id = uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_;

    manager.subscribe<SubscriptionManager::MessageTag>(port_id, adapters);

    const auto &subscriptions = manager.getSubscriptions();
    CHECK(subscriptions.size() == 1);
    CHECK(subscriptions[0]->port_id == port_id);
    CHECK(adapter1.cyphalRxSubscribeCallCount == 1);
    CHECK(adapter2.cyphalRxSubscribeCallCount == 1);

    manager.unsubscribe<SubscriptionManager::MessageTag>(port_id, adapters);
    CHECK(subscriptions.size() == 0);
    CHECK(adapter1.cyphalRxUnsubscribeCallCount == 1);
    CHECK(adapter2.cyphalRxUnsubscribeCallCount == 1);
}

TEST_CASE("SubscriptionManager: Subscribe and Unsubscribe Single Request Port")
{
    SubscriptionManager manager;
    DummyAdapter adapter1(42), adapter2(43);
    auto adapters = createAdapters(adapter1, adapter2);
    const CyphalPortID port_id = uavcan_node_GetInfo_1_0_FIXED_PORT_ID_;

    manager.subscribe<SubscriptionManager::RequestTag>(port_id, adapters);

    const auto &subscriptions = manager.getSubscriptions();
    CHECK(subscriptions.size() == 1);
    CHECK(subscriptions[0]->port_id == port_id);
    CHECK(adapter1.cyphalRxSubscribeCallCount == 1);
    CHECK(adapter2.cyphalRxSubscribeCallCount == 1);

    manager.unsubscribe<SubscriptionManager::RequestTag>(port_id, adapters);
    CHECK(subscriptions.size() == 0);
    CHECK(adapter1.cyphalRxUnsubscribeCallCount == 1);
    CHECK(adapter2.cyphalRxUnsubscribeCallCount == 1);
}

TEST_CASE("SubscriptionManager: Subscribe and Unsubscribe Single Response Port")
{
    SubscriptionManager manager;
    DummyAdapter adapter1(42), adapter2(43);
    auto adapters = createAdapters(adapter1, adapter2);
    const CyphalPortID port_id = uavcan_node_GetInfo_1_0_FIXED_PORT_ID_;

    manager.subscribe<SubscriptionManager::ResponseTag>(port_id, adapters);

    const auto &subscriptions = manager.getSubscriptions();
    CHECK(subscriptions.size() == 1);
    CHECK(subscriptions[0]->port_id == port_id);
    CHECK(adapter1.cyphalRxSubscribeCallCount == 1);
    CHECK(adapter2.cyphalRxSubscribeCallCount == 1);

    manager.unsubscribe<SubscriptionManager::ResponseTag>(port_id, adapters);
    CHECK(subscriptions.size() == 0);
    CHECK(adapter1.cyphalRxUnsubscribeCallCount == 1);
    CHECK(adapter2.cyphalRxUnsubscribeCallCount == 1);
}

TEST_CASE("SubscriptionManager: Subscribe and Unsubscribe List of Message Ports")
{
    SubscriptionManager manager;
    DummyAdapter adapter1(42), adapter2(43);
    auto adapters = createAdapters(adapter1, adapter2);

    std::vector<CyphalPortID> port_ids = {
        uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_,
        uavcan_node_port_List_1_0_FIXED_PORT_ID_};

    manager.subscribe<SubscriptionManager::MessageTag, std::vector<CyphalPortID>>(port_ids, adapters);

    const auto &subscriptions = manager.getSubscriptions();
    CHECK(subscriptions.size() == 2);
    CHECK(subscriptions[0]->port_id == port_ids[0]);
    CHECK(subscriptions[1]->port_id == port_ids[1]);
    CHECK(adapter1.cyphalRxSubscribeCallCount == 2);
    CHECK(adapter2.cyphalRxSubscribeCallCount == 2);

    manager.unsubscribe<SubscriptionManager::MessageTag, std::vector<CyphalPortID>>(port_ids, adapters);
    CHECK(subscriptions.size() == 0);
    CHECK(adapter1.cyphalRxUnsubscribeCallCount == 2);
    CHECK(adapter2.cyphalRxUnsubscribeCallCount == 2);
}

TEST_CASE("SubscriptionManager: Subscribe to non existent port")
{
    SubscriptionManager manager;
    DummyAdapter adapter1(42), adapter2(43);
    auto adapters = createAdapters(adapter1, adapter2);
    const CyphalPortID port_id = 65535;  // Non-existent port

    manager.subscribe<SubscriptionManager::MessageTag>(port_id, adapters);

    const auto &subscriptions = manager.getSubscriptions();
    CHECK(subscriptions.size() == 0);
    CHECK(adapter1.cyphalRxSubscribeCallCount == 0);
    CHECK(adapter2.cyphalRxSubscribeCallCount == 0);

    manager.unsubscribe<SubscriptionManager::MessageTag>(port_id, adapters);
    CHECK(subscriptions.size() == 0);
    CHECK(adapter1.cyphalRxUnsubscribeCallCount == 0);
    CHECK(adapter2.cyphalRxUnsubscribeCallCount == 0);
}

TEST_CASE("SubscriptionManager: Multiple Subscriptions and Unsubscriptions") {
    SubscriptionManager manager;
    DummyAdapter adapter1(42), adapter2(43);
    auto adapters = createAdapters(adapter1, adapter2);
    const CyphalPortID heartbeat_port = uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_;
    const CyphalPortID getinfo_port = uavcan_node_GetInfo_1_0_FIXED_PORT_ID_;

    // Subscribe to Heartbeat
    manager.subscribe<SubscriptionManager::MessageTag>(heartbeat_port, adapters);
    CHECK(manager.getSubscriptions().size() == 1);
    CHECK(adapter1.cyphalRxSubscribeCallCount == 1);
    CHECK(adapter2.cyphalRxSubscribeCallCount == 1);

    // Subscribe to GetInfo (Request)
    manager.subscribe<SubscriptionManager::RequestTag>(getinfo_port, adapters);
    CHECK(manager.getSubscriptions().size() == 2);
    CHECK(adapter1.cyphalRxSubscribeCallCount == 2);
    CHECK(adapter2.cyphalRxSubscribeCallCount == 2);

    // Unsubscribe from Heartbeat
    manager.unsubscribe<SubscriptionManager::MessageTag>(heartbeat_port, adapters);
    CHECK(manager.getSubscriptions().size() == 1);
    CHECK(adapter1.cyphalRxUnsubscribeCallCount == 1);
    CHECK(adapter2.cyphalRxUnsubscribeCallCount == 1);

    // Unsubscribe from GetInfo
    manager.unsubscribe<SubscriptionManager::RequestTag>(getinfo_port, adapters);
    CHECK(manager.getSubscriptions().size() == 0);
    CHECK(adapter1.cyphalRxUnsubscribeCallCount == 2);
    CHECK(adapter2.cyphalRxUnsubscribeCallCount == 2);
}

TEST_CASE("SubscriptionManager: Correct Transfer Kind, Extent and Timeout are passed to adapters") {
    SubscriptionManager manager;
    DummyAdapter adapter1(42), adapter2(43);
    auto adapters = createAdapters(adapter1, adapter2);
    const CyphalPortID heartbeat_port = uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_;

    // Subscribe to Heartbeat
    manager.subscribe<SubscriptionManager::MessageTag>(heartbeat_port, adapters);

    // Validate that the subscription information was correctly passed to the adapters
    CHECK(adapter1.lastPortID == heartbeat_port);
    CHECK(adapter1.lastExtent == uavcan_node_Heartbeat_1_0_EXTENT_BYTES_);
    CHECK(adapter1.lastTransferKind == CyphalTransferKindMessage);
    CHECK(adapter1.lastTimeout == 1000);  // As defined in your subscribe method

    CHECK(adapter2.lastPortID == heartbeat_port);
    CHECK(adapter2.lastExtent == uavcan_node_Heartbeat_1_0_EXTENT_BYTES_);
    CHECK(adapter2.lastTransferKind == CyphalTransferKindMessage);
    CHECK(adapter2.lastTimeout == 1000);

    // Unsubscribe from Heartbeat and then reset state in adapter
    manager.unsubscribe<SubscriptionManager::MessageTag>(heartbeat_port, adapters);

    //Reset the state in the adapter
    adapter1.resetCounts();
    adapter2.resetCounts();

    const CyphalPortID getinfo_port = uavcan_node_GetInfo_1_0_FIXED_PORT_ID_;
    // Subscribe to GetInfo (Request)
    manager.subscribe<SubscriptionManager::RequestTag>(getinfo_port, adapters);

    CHECK(adapter1.lastPortID == getinfo_port);
    CHECK(adapter1.lastExtent == uavcan_node_GetInfo_Request_1_0_EXTENT_BYTES_);
    CHECK(adapter1.lastTransferKind == CyphalTransferKindRequest);
    CHECK(adapter1.lastTimeout == 1000);  // As defined in your subscribe method

    CHECK(adapter2.lastPortID == getinfo_port);
    CHECK(adapter2.lastExtent == uavcan_node_GetInfo_Request_1_0_EXTENT_BYTES_);
    CHECK(adapter2.lastTransferKind == CyphalTransferKindRequest);
    CHECK(adapter2.lastTimeout == 1000);
}

TEST_CASE("SubscriptionManager: Subscribe and Unsubscribe using CyphalSubscription* directly")
{
    SubscriptionManager manager;
    DummyAdapter adapter1(42), adapter2(43);
    auto adapters = createAdapters(adapter1, adapter2);

    // Get the CyphalSubscription for Heartbeat message
    const CyphalSubscription* heartbeat_subscription = findMessageByPortIdRuntime(uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_);
    REQUIRE(heartbeat_subscription != nullptr); // Ensure the subscription is found

    // Subscribe using the CyphalSubscription*
    manager.subscribe(heartbeat_subscription, adapters);

    const auto &subscriptions = manager.getSubscriptions();
    CHECK(subscriptions.size() == 1);
    CHECK(subscriptions[0] == heartbeat_subscription);
    CHECK(adapter1.cyphalRxSubscribeCallCount == 1);
    CHECK(adapter2.cyphalRxSubscribeCallCount == 1);
    CHECK(adapter1.lastPortID == heartbeat_subscription->port_id);
    CHECK(adapter2.lastPortID == heartbeat_subscription->port_id);


    // Unsubscribe using the CyphalSubscription*
    manager.unsubscribe(heartbeat_subscription, adapters);

    CHECK(subscriptions.size() == 0);
    CHECK(adapter1.cyphalRxUnsubscribeCallCount == 1);
    CHECK(adapter2.cyphalRxUnsubscribeCallCount == 1);
    CHECK(adapter1.lastPortID == heartbeat_subscription->port_id);
    CHECK(adapter2.lastPortID == heartbeat_subscription->port_id);

}

TEST_CASE("SubscriptionManager: Subscribe and Unsubscribe using CyphalSubscription* when subscription not found")
{
    SubscriptionManager manager;
    DummyAdapter adapter1(42), adapter2(43);
    auto adapters = createAdapters(adapter1, adapter2);

    //Craft a CyphalSubscription that will not be found by the manager.
    CyphalSubscription bad_sub{65000, 100, CyphalTransferKindMessage};

    // Subscribe using the CyphalSubscription*
    manager.subscribe(&bad_sub, adapters);

    const auto &subscriptions = manager.getSubscriptions();
    CHECK(subscriptions.size() == 1);
    CHECK(subscriptions[0] == &bad_sub);
    CHECK(adapter1.cyphalRxSubscribeCallCount == 1);
    CHECK(adapter2.cyphalRxSubscribeCallCount == 1);
    CHECK(adapter1.lastPortID == bad_sub.port_id);
    CHECK(adapter2.lastPortID == bad_sub.port_id);

    // Unsubscribe using the CyphalSubscription*
    manager.unsubscribe(&bad_sub, adapters);

    CHECK(subscriptions.size() == 0);
    CHECK(adapter1.cyphalRxUnsubscribeCallCount == 1);
    CHECK(adapter2.cyphalRxUnsubscribeCallCount == 1);
    CHECK(adapter1.lastPortID == bad_sub.port_id);
    CHECK(adapter2.lastPortID == bad_sub.port_id);
}

TEST_CASE("SubscriptionManager: Subscribe and Unsubscribe Message")
{
    SubscriptionManager manager;
    DummyAdapter adapter1(42), adapter2(43);
    auto adapters = createAdapters(adapter1, adapter2);
    constexpr CyphalPortID port_id = uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_;

    const CyphalSubscription* subscription = findMessageByPortIdRuntime(port_id);
    REQUIRE(subscription == findMessageByPortIdCompileTime<port_id>());
    REQUIRE(subscription != nullptr); // Ensure the subscription is found

    // Subscribe using the CyphalSubscription*
    manager.subscribe(subscription, adapters);
    const auto &subscriptions = manager.getSubscriptions();
    CHECK(subscriptions.size() == 1);
    CHECK(subscriptions[0] == subscription);
    CHECK(subscriptions[0]->port_id == subscription->port_id);
    CHECK(subscriptions[0]->extent == subscription->extent);
    CHECK(subscriptions[0]->extent == uavcan_node_Heartbeat_1_0_EXTENT_BYTES_);
    CHECK(subscriptions[0]->transfer_kind == subscription->transfer_kind);
    
    // Unsubscribe using the CyphalSubscription*
    manager.unsubscribe(subscription, adapters);
    CHECK(subscriptions.size() == 0);

    manager.subscribe<SubscriptionManager::MessageTag>(port_id, adapters);
    const auto &subscriptions_ = manager.getSubscriptions();
    CHECK(subscriptions_.size() == 1);
    CHECK(subscriptions_[0] == subscription);
    CHECK(subscriptions_[0]->port_id == subscription->port_id);
    CHECK(subscriptions_[0]->extent == subscription->extent);
    CHECK(subscriptions_[0]->extent == uavcan_node_Heartbeat_1_0_EXTENT_BYTES_);
    CHECK(subscriptions_[0]->transfer_kind == subscription->transfer_kind);
}

TEST_CASE("SubscriptionManager: Subscribe and Unsubscribe Request")
{
    SubscriptionManager manager;
    DummyAdapter adapter1(42), adapter2(43);
    auto adapters = createAdapters(adapter1, adapter2);
    constexpr CyphalPortID port_id = uavcan_node_GetInfo_1_0_FIXED_PORT_ID_;

    const CyphalSubscription* subscription = findRequestByPortIdRuntime(port_id);
    REQUIRE(subscription == findRequestByPortIdCompileTime<port_id>());
    REQUIRE(subscription != nullptr); // Ensure the subscription is found

    // Subscribe using the CyphalSubscription*
    manager.subscribe(subscription, adapters);
    const auto &subscriptions = manager.getSubscriptions();
    CHECK(subscriptions.size() == 1);
    CHECK(subscriptions[0] == subscription);
    CHECK(subscriptions[0]->port_id == subscription->port_id);
    CHECK(subscriptions[0]->extent == subscription->extent);
    CHECK(subscriptions[0]->extent == uavcan_node_GetInfo_Request_1_0_EXTENT_BYTES_);
    CHECK(subscriptions[0]->transfer_kind == subscription->transfer_kind);
    
    // Unsubscribe using the CyphalSubscription*
    manager.unsubscribe(subscription, adapters);
    CHECK(subscriptions.size() == 0);

    manager.subscribe<SubscriptionManager::RequestTag>(port_id, adapters);
    const auto &subscriptions_ = manager.getSubscriptions();
    CHECK(subscriptions_.size() == 1);
    CHECK(subscriptions_[0] == subscription);
    CHECK(subscriptions_[0]->port_id == subscription->port_id);
    CHECK(subscriptions_[0]->extent == subscription->extent);
    CHECK(subscriptions_[0]->extent == uavcan_node_GetInfo_Request_1_0_EXTENT_BYTES_);
    CHECK(subscriptions_[0]->transfer_kind == subscription->transfer_kind);
}

TEST_CASE("SubscriptionManager: Subscribe and Unsubscribe Response")
{
    SubscriptionManager manager;
    DummyAdapter adapter1(42), adapter2(43);
    auto adapters = createAdapters(adapter1, adapter2);
    constexpr CyphalPortID port_id = uavcan_node_GetInfo_1_0_FIXED_PORT_ID_;

    const CyphalSubscription* subscription = findResponseByPortIdRuntime(port_id);
    REQUIRE(subscription == findResponseByPortIdCompileTime<port_id>());
    REQUIRE(subscription != nullptr); // Ensure the subscription is found

    // Subscribe using the CyphalSubscription*
    manager.subscribe(subscription, adapters);
    const auto &subscriptions = manager.getSubscriptions();
    CHECK(subscriptions.size() == 1);
    CHECK(subscriptions[0] == subscription);
    CHECK(subscriptions[0]->port_id == subscription->port_id);
    CHECK(subscriptions[0]->extent == subscription->extent);
    CHECK(subscriptions[0]->extent == uavcan_node_GetInfo_Response_1_0_EXTENT_BYTES_);
    CHECK(subscriptions[0]->transfer_kind == subscription->transfer_kind);
    
    // Unsubscribe using the CyphalSubscription*
    manager.unsubscribe(subscription, adapters);
    CHECK(subscriptions.size() == 0);

    manager.subscribe<SubscriptionManager::ResponseTag>(port_id, adapters);
    const auto &subscriptions_ = manager.getSubscriptions();
    CHECK(subscriptions_.size() == 1);
    CHECK(subscriptions_[0] == subscription);
    CHECK(subscriptions_[0]->port_id == subscription->port_id);
    CHECK(subscriptions_[0]->extent == subscription->extent);
    CHECK(subscriptions_[0]->extent == uavcan_node_GetInfo_Response_1_0_EXTENT_BYTES_);
    CHECK(subscriptions_[0]->transfer_kind == subscription->transfer_kind);
}

TEST_CASE("SubscriptionManager: capacity overflow prevents new subscriptions")
{
    SubscriptionManager sm;
    DummyAdapter a1(1), a2(2);
    auto adapters = createAdapters(a1, a2);

    // Keep subscriptions alive for the lifetime of SubscriptionManager
    std::array<CyphalSubscription, SubscriptionManager::NUM_SUBSCRIPTIONS> subs{};
    for (size_t i = 0; i < SubscriptionManager::NUM_SUBSCRIPTIONS; i++)
    {
        subs[i] = CyphalSubscription{static_cast<CyphalPortID>(2000 + i), 10, CyphalTransferKindMessage};
        sm.subscribe(&subs[i], adapters);
    }

    CHECK(sm.getSubscriptions().size() == SubscriptionManager::NUM_SUBSCRIPTIONS);
    int before = a1.cyphalRxSubscribeCallCount;

    // Attempt to add one more subscription
    const CyphalSubscription* port_list = findMessageByPortIdRuntime(uavcan_node_port_List_1_0_FIXED_PORT_ID_);
    sm.subscribe(port_list, adapters);

    // No change expected
    CHECK(sm.getSubscriptions().size() == SubscriptionManager::NUM_SUBSCRIPTIONS);
    CHECK(a1.cyphalRxSubscribeCallCount == before);
}

TEST_CASE("SubscriptionManager: non-existent Request and Response ports do not subscribe")
{
    SubscriptionManager sm;
    DummyAdapter a1(1), a2(2);
    auto adapters = createAdapters(a1, a2);

    sm.subscribe<SubscriptionManager::RequestTag>(65535, adapters);
    sm.subscribe<SubscriptionManager::ResponseTag>(65534, adapters);

    CHECK(sm.getSubscriptions().size() == 0);
    CHECK(a1.cyphalRxSubscribeCallCount == 0);
    CHECK(a2.cyphalRxSubscribeCallCount == 0);
}

TEST_CASE("SubscriptionManager: unsubscribe(Tag, port_id) on missing subscription does nothing")
{
    SubscriptionManager sm;
    DummyAdapter a1(1), a2(2);
    auto adapters = createAdapters(a1, a2);

    sm.unsubscribe<SubscriptionManager::MessageTag>(9999, adapters);
    sm.unsubscribe<SubscriptionManager::RequestTag>(9998, adapters);
    sm.unsubscribe<SubscriptionManager::ResponseTag>(9997, adapters);

    CHECK(sm.getSubscriptions().size() == 0);
    CHECK(a1.cyphalRxUnsubscribeCallCount == 0);
    CHECK(a2.cyphalRxUnsubscribeCallCount == 0);
}

TEST_CASE("SubscriptionManager: duplicate subscriptions are ignored")
{
    SubscriptionManager sm;
    DummyAdapter a1(1), a2(2);
    auto adapters = createAdapters(a1, a2);

    const CyphalPortID hb_port = uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_;
    const CyphalPortID info_port = uavcan_node_GetInfo_1_0_FIXED_PORT_ID_;

    // Subscribe twice to the same message port
    sm.subscribe<SubscriptionManager::MessageTag>(hb_port, adapters);
    sm.subscribe<SubscriptionManager::MessageTag>(hb_port, adapters);

    // Subscribe via a separate CyphalSubscription instance with same (kind, port_id)
    CyphalSubscription hb_copy{hb_port, uavcan_node_Heartbeat_1_0_EXTENT_BYTES_, CyphalTransferKindMessage};
    sm.subscribe(&hb_copy, adapters);

    CHECK(sm.getSubscriptions().size() == 1);
    CHECK(a1.cyphalRxSubscribeCallCount == 1);
    CHECK(a2.cyphalRxSubscribeCallCount == 1);

    // Same port_id with different transfer_kind (Request vs Response) must BOTH be accepted
    sm.subscribe<SubscriptionManager::RequestTag>(info_port, adapters);
    sm.subscribe<SubscriptionManager::ResponseTag>(info_port, adapters);

    CHECK(sm.getSubscriptions().size() == 3);
    CHECK(a1.cyphalRxSubscribeCallCount == 3);
    CHECK(a2.cyphalRxSubscribeCallCount == 3);
}

TEST_CASE("SubscriptionManager: nullptr subscription is a safe no-op")
{
    SubscriptionManager sm;
    DummyAdapter a1(1), a2(2);
    auto adapters = createAdapters(a1, a2);

    const CyphalSubscription* null_sub = nullptr;
    sm.subscribe(null_sub, adapters);
    sm.unsubscribe(null_sub, adapters);

    CHECK(sm.getSubscriptions().size() == 0);
    CHECK(a1.cyphalRxSubscribeCallCount == 0);
    CHECK(a1.cyphalRxUnsubscribeCallCount == 0);
}

namespace
{
struct CompileTimePureTask
{
    void initialize(uint32_t) {}
};

struct CompileTimeSubPubTask
{
    static constexpr std::array<CyphalPortID, 1> subscriptions{
        uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_
    };
    static constexpr std::array<CyphalPortID, 1> publications{
        uavcan_node_port_List_1_0_FIXED_PORT_ID_
    };

    void initialize(uint32_t) {}
    void handleMessage(const std::shared_ptr<CyphalTransfer>&) {}
};

struct CompileTimeServiceTask
{
    static constexpr std::array<CyphalPortID, 2> subscriptions{
        uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_, // intentional overlap
        uavcan_node_port_List_1_0_FIXED_PORT_ID_
    };
    static constexpr std::array<CyphalPortID, 1> servers{
        uavcan_file_Write_1_1_FIXED_PORT_ID_
    };
    static constexpr std::array<CyphalPortID, 1> clients{
        uavcan_file_Read_1_1_FIXED_PORT_ID_
    };

    void initialize(uint32_t) {}
    void handleMessage(const std::shared_ptr<CyphalTransfer>&) {}
};
} // namespace

TEST_CASE("SubscriptionManager: subscribeAll with real ServiceManager")
{
    SubscriptionManager sm;
    DummyAdapter a1(1), a2(2);
    auto adapters = createAdapters(a1, a2);

    ServiceManager service_manager{
        emplace_task<CompileTimePureTask>(),
        emplace_task<CompileTimeSubPubTask>(),
        emplace_task<CompileTimeServiceTask>()
    };

    sm.subscribeAll(service_manager, adapters);

    const auto& subs = sm.getSubscriptions();
    // 2 unique messages (Heartbeat + port.List) + 1 server request + 1 client response = 4
    // (publications must NOT be subscribed, and overlapping Heartbeat must be deduplicated)
    CHECK(subs.size() == 4);
    CHECK(a1.cyphalRxSubscribeCallCount == 4);
    CHECK(a2.cyphalRxSubscribeCallCount == 4);

    CHECK(subs.containsIf([&](auto* s) {
        return s->transfer_kind == CyphalTransferKindMessage &&
               s->port_id == uavcan_node_Heartbeat_1_0_FIXED_PORT_ID_;
    }));
    CHECK(subs.containsIf([&](auto* s) {
        return s->transfer_kind == CyphalTransferKindMessage &&
               s->port_id == uavcan_node_port_List_1_0_FIXED_PORT_ID_;
    }));
    CHECK(subs.containsIf([&](auto* s) {
        return s->transfer_kind == CyphalTransferKindRequest &&
               s->port_id == uavcan_file_Write_1_1_FIXED_PORT_ID_;
    }));
    CHECK(subs.containsIf([&](auto* s) {
        return s->transfer_kind == CyphalTransferKindResponse &&
               s->port_id == uavcan_file_Read_1_1_FIXED_PORT_ID_;
    }));
}