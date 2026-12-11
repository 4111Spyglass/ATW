#ifndef _ServiceManager_HPP_
#define _ServiceManager_HPP_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <tuple>
#include <type_traits>
#include <utility>

#include "task_traits.hpp"
#include "cyphal.hpp"

template <typename T, typename... Args>
struct TaskFactory
{
    using task_type = T;
    std::tuple<Args...> args;

    T operator()()
    {
        return std::apply([](auto&&... a) -> T {
            return T(std::forward<decltype(a)>(a)...);
        }, std::move(args));
    }
};

template <typename T, typename... Args>
TaskFactory<T, Args...> emplace_task(Args&&... args)
{
    return TaskFactory<T, Args...>{std::forward_as_tuple(std::forward<Args>(args)...)};
}

template <typename T>
struct TaskSlot
{
    T value;

    template <typename Factory>
    explicit TaskSlot(Factory&& factory)
        : value(std::forward<Factory>(factory)())
    {
    }

    TaskSlot(const TaskSlot&) = delete;
    TaskSlot& operator=(const TaskSlot&) = delete;
};

template <typename... Tasks>
class ServiceManager
{
public:
    static constexpr auto kSubscriptions = collectUniquePorts<PortRole::Subscription, Tasks...>();
    static constexpr auto kPublications  = collectUniquePorts<PortRole::Publication,  Tasks...>();
    static constexpr auto kClients       = collectUniquePorts<PortRole::Client,       Tasks...>();
    static constexpr auto kServers       = collectUniquePorts<PortRole::Server,       Tasks...>();

    static_assert((validateTaskPorts<Tasks>() && ...));

    static constexpr NodePortView kNodePorts{
        makePortSpan(kSubscriptions),
        makePortSpan(kPublications),
        makePortSpan(kClients),
        makePortSpan(kServers)
    };

    ServiceManager() = delete;
    ServiceManager(const ServiceManager&) = delete;
    ServiceManager& operator=(const ServiceManager&) = delete;

    template <typename... Factories>
        requires (sizeof...(Factories) == sizeof...(Tasks))
    explicit ServiceManager(Factories&&... factories)
        : tasks_(std::forward<Factories>(factories)...)
    {
        std::apply([](auto&... slot) {
            (injectNodePorts(slot.value), ...);
        }, tasks_);
    }

    template <typename TaskT>
    static void injectNodePorts(TaskT& task)
    {
        if constexpr (NeedsNodePorts<TaskT>)
        {
            task.setNodePorts(kNodePorts);
        }
    }

    void initializeServices(uint32_t now)
    {
        std::apply([now](auto&... slot) {
            (slot.value.initialize(now), ...);
        }, tasks_);
    }

    void handleServices()
    {
        std::apply([](auto&... slot) {
            (runTask(slot.value), ...);
        }, tasks_);
    }

    void handleMessage(const std::shared_ptr<CyphalTransfer>& transfer)
    {
        if (!transfer)
            return;

        const CyphalTransferKind kind = transfer->metadata.transfer_kind;
        const CyphalPortID port       = transfer->metadata.port_id;

        std::apply([&](auto&... slot) {
            (dispatchIfMatches(slot.value, kind, port, transfer), ...);
        }, tasks_);
    }

    template <typename T>
    T& getTask() { return std::get<TaskSlot<T>>(tasks_).value; }

    template <size_t Index>
    auto& getTask() { return std::get<Index>(tasks_).value; }

    static constexpr size_t taskCount() { return sizeof...(Tasks); }

    template <typename T>
    static constexpr bool hasTask()
    {
        return (std::is_same_v<T, Tasks> || ...);
    }

private:
    template <typename TaskT>
    static void dispatchIfMatches(TaskT& task,
                                CyphalTransferKind kind,
                                CyphalPortID port,
                                const std::shared_ptr<CyphalTransfer>& transfer)
    {
        using CleanT = std::remove_cvref_t<TaskT>;

        if constexpr (HasSubscriptions<CleanT> || HasServers<CleanT> || HasClients<CleanT>)
        {
            bool matched = false;

            if constexpr (HasSubscriptions<CleanT>)
            {
                if (kind == CyphalTransferKindMessage &&
                    containsPort(std::span<const CyphalPortID>{CleanT::subscriptions}, port))
                {
                    matched = true;
                }
            }
            if constexpr (HasServers<CleanT>)
            {
                if (!matched &&
                    kind == CyphalTransferKindRequest &&
                    containsPort(std::span<const CyphalPortID>{CleanT::servers}, port))
                {
                    matched = true;
                }
            }
            if constexpr (HasClients<CleanT>)
            {
                if (!matched &&
                    kind == CyphalTransferKindResponse &&
                    containsPort(std::span<const CyphalPortID>{CleanT::clients}, port))
                {
                    matched = true;
                }
            }

            if (matched)
            {
                task.handleMessage(transfer);
            }
        }
    }

private:
    std::tuple<TaskSlot<Tasks>...> tasks_;
};

template <typename... Factories>
ServiceManager(Factories&&...)
    -> ServiceManager<typename std::remove_cvref_t<Factories>::task_type...>;

#endif /* _ServiceManager_HPP_ */