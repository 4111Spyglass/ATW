#ifndef INC_SubscriptionManager_HPP_
#define INC_SubscriptionManager_HPP_

#include <cstdint>
#include <cstddef>
#include <memory>
#include <tuple>
#include <algorithm>
#include <type_traits>
#include <utility>

#include "ArrayList.hpp"
#include "Task.hpp"
#include "task_traits.hpp"
#include "cyphal.hpp"
#include "cyphal_subscriptions.hpp"

class SubscriptionManager
{
public:
    static constexpr size_t NUM_SUBSCRIPTIONS = 16;

    struct MessageTag {};
    struct RequestTag {};
    struct ResponseTag {};

public:
    SubscriptionManager() = default;
    SubscriptionManager(const SubscriptionManager&) = delete;
    SubscriptionManager& operator=(const SubscriptionManager&) = delete;

    template <typename... Adapters>
    void subscribe(const CyphalSubscription* subscription, std::tuple<Adapters...>& adapters);

    template <typename... Tasks, typename... Adapters>
    void subscribeAllTasks(std::tuple<Adapters...>& adapters);

    template <template <typename...> class ServiceMgr, typename... Tasks, typename... Adapters>
    void subscribeAll(const ServiceMgr<Tasks...>&, std::tuple<Adapters...>& adapters);

    // MULTI‑PORT OVERLOAD — only enabled for containers
    template <typename Tag, typename PortIDs, typename... Adapters>
    std::enable_if_t<!std::is_integral_v<PortIDs>, void>
    subscribe(const PortIDs& port_ids, std::tuple<Adapters...>& adapters)
    {
        for (auto port_id : port_ids)
            subscribe<Tag>(port_id, adapters);
    }

    // SINGLE‑PORT OVERLOAD — only enabled for integral CyphalPortID
    template <typename Tag, typename... Adapters>
    std::enable_if_t<std::is_integral_v<CyphalPortID>, void>
    subscribe(const CyphalPortID port_id, std::tuple<Adapters...>& adapters)
    {
        const CyphalSubscription* subscription = nullptr;

        if constexpr (std::is_same_v<Tag, MessageTag>)
            subscription = findMessageByPortIdRuntime(port_id);
        else if constexpr (std::is_same_v<Tag, RequestTag>)
            subscription = findRequestByPortIdRuntime(port_id);
        else if constexpr (std::is_same_v<Tag, ResponseTag>)
            subscription = findResponseByPortIdRuntime(port_id);

        if (subscription)
            subscribe(subscription, adapters);
    }

    template <typename... Adapters>
    void unsubscribe(const CyphalSubscription* subscription, std::tuple<Adapters...>& adapters);

    // MULTI‑PORT OVERLOAD — only enabled for containers
    template <typename Tag, typename PortIDs, typename... Adapters>
    std::enable_if_t<!std::is_integral_v<PortIDs>, void>
    unsubscribe(const PortIDs& port_ids, std::tuple<Adapters...>& adapters)
    {
        for (auto port_id : port_ids)
            unsubscribe<Tag>(port_id, adapters);
    }

    // SINGLE‑PORT OVERLOAD — only enabled for integral CyphalPortID
    template <typename Tag, typename... Adapters>
    std::enable_if_t<std::is_integral_v<CyphalPortID>, void>
    unsubscribe(const CyphalPortID port_id, std::tuple<Adapters...>& adapters)
    {
        const CyphalSubscription* subscription = nullptr;

        if constexpr (std::is_same_v<Tag, MessageTag>)
            subscription = findMessageByPortIdRuntime(port_id);
        else if constexpr (std::is_same_v<Tag, RequestTag>)
            subscription = findRequestByPortIdRuntime(port_id);
        else if constexpr (std::is_same_v<Tag, ResponseTag>)
            subscription = findResponseByPortIdRuntime(port_id);

        if (subscription)
            unsubscribe(subscription, adapters);
    }

    const ArrayList<const CyphalSubscription*, NUM_SUBSCRIPTIONS>&
    getSubscriptions() const { return subscriptions_; }

private:
    template <typename Tag, CyphalPortID PortID>
    static consteval const CyphalSubscription* findSubscriptionCompileTime()
    {
        if constexpr (std::is_same_v<Tag, MessageTag>)
            return findMessageByPortIdCompileTime<PortID>();
        else if constexpr (std::is_same_v<Tag, RequestTag>)
            return findRequestByPortIdCompileTime<PortID>();
        else if constexpr (std::is_same_v<Tag, ResponseTag>)
            return findResponseByPortIdCompileTime<PortID>();
        else
            return nullptr;
    }

    template <typename Tag, CyphalPortID PortID, typename... Adapters>
    void subscribeCompileTime(std::tuple<Adapters...>& adapters)
    {
        constexpr const CyphalSubscription* sub = findSubscriptionCompileTime<Tag, PortID>();
        static_assert(sub != nullptr, "Task port_id not found in CYPHAL_* compile-time table");
        subscribe(sub, adapters);
    }

    template <typename Tag, typename TaskT, size_t... Is, typename... Adapters>
    void subscribeTaskRole(std::index_sequence<Is...>, std::tuple<Adapters...>& adapters)
    {
        if constexpr (std::is_same_v<Tag, MessageTag>)
            (subscribeCompileTime<Tag, TaskT::subscriptions[Is]>(adapters), ...);
        else if constexpr (std::is_same_v<Tag, RequestTag>)
            (subscribeCompileTime<Tag, TaskT::servers[Is]>(adapters), ...);
        else if constexpr (std::is_same_v<Tag, ResponseTag>)
            (subscribeCompileTime<Tag, TaskT::clients[Is]>(adapters), ...);
    }

    template <typename TaskT, typename... Adapters>
    void subscribeTask(std::tuple<Adapters...>& adapters)
    {
        using CleanT = std::remove_cvref_t<TaskT>;

        if constexpr (HasSubscriptions<CleanT>)
        {
            subscribeTaskRole<MessageTag, CleanT>(
                std::make_index_sequence<std::size(CleanT::subscriptions)>{}, adapters);
        }
        if constexpr (HasServers<CleanT>)
        {
            subscribeTaskRole<RequestTag, CleanT>(
                std::make_index_sequence<std::size(CleanT::servers)>{}, adapters);
        }
        if constexpr (HasClients<CleanT>)
        {
            subscribeTaskRole<ResponseTag, CleanT>(
                std::make_index_sequence<std::size(CleanT::clients)>{}, adapters);
        }
    }

private:
    ArrayList<const CyphalSubscription*, NUM_SUBSCRIPTIONS> subscriptions_;
};

// -----------------------------------------------------------------------------
// IMPLEMENTATIONS
// -----------------------------------------------------------------------------

template <typename... Adapters>
void SubscriptionManager::subscribe(const CyphalSubscription* subscription, std::tuple<Adapters...>& adapters)
{
    if (!subscription)
        return;

    const bool already_subscribed = std::any_of(
        subscriptions_.begin(), subscriptions_.end(),
        [&](const CyphalSubscription* existing) {
            return existing->transfer_kind == subscription->transfer_kind &&
                   existing->port_id == subscription->port_id;
        });

    if (already_subscribed)
        return;

    if (subscriptions_.full())
        return;

    subscriptions_.push(subscription);

    std::apply([&](auto&... adapter) {
        ((adapter.cyphalRxSubscribe(subscription->transfer_kind,
                                    subscription->port_id,
                                    subscription->extent,
                                    1000)), ...);
    }, adapters);
}

template <typename... Adapters>
void SubscriptionManager::unsubscribe(const CyphalSubscription* subscription, std::tuple<Adapters...>& adapters)
{
    if (!subscription)
        return;

    std::apply([&](auto&... adapter) {
        ((adapter.cyphalRxUnsubscribe(subscription->transfer_kind,
                                      subscription->port_id)), ...);
    }, adapters);

    subscriptions_.removeIf([&](const CyphalSubscription* s) {
        return s->transfer_kind == subscription->transfer_kind && s->port_id == subscription->port_id;
    });
}

template <typename... Tasks, typename... Adapters>
void SubscriptionManager::subscribeAllTasks(std::tuple<Adapters...>& adapters)
{
    (subscribeTask<Tasks>(adapters), ...);
}

template <template <typename...> class ServiceMgr, typename... Tasks, typename... Adapters>
void SubscriptionManager::subscribeAll(const ServiceMgr<Tasks...>&, std::tuple<Adapters...>& adapters)
{
    subscribeAllTasks<Tasks...>(adapters);
}

#endif // INC_SubscriptionManager_HPP_
