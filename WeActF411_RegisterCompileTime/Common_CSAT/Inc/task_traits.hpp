#ifndef INC_TASKTRAITS_HPP_
#define INC_TASKTRAITS_HPP_

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <span>
#include <type_traits>

#include "cyphal.hpp"

// Concepts detecting static constexpr port declarations on task types
template <typename T>
concept HasSubscriptions = requires {
    { std::remove_cvref_t<T>::subscriptions } -> std::convertible_to<std::span<const CyphalPortID>>;
};

template <typename T>
concept HasPublications = requires {
    { std::remove_cvref_t<T>::publications } -> std::convertible_to<std::span<const CyphalPortID>>;
};

template <typename T>
concept HasClients = requires {
    { std::remove_cvref_t<T>::clients } -> std::convertible_to<std::span<const CyphalPortID>>;
};

template <typename T>
concept HasServers = requires {
    { std::remove_cvref_t<T>::servers } -> std::convertible_to<std::span<const CyphalPortID>>;
};

// Non-owning view over compile-time port lists (used by TaskSendNodePortList, etc.)
struct NodePortView
{
    std::span<const CyphalPortID> subscriptions{};
    std::span<const CyphalPortID> publications{};
    std::span<const CyphalPortID> clients{};
    std::span<const CyphalPortID> servers{};
};

template <typename T>
concept NeedsNodePorts = requires(std::remove_cvref_t<T>& t, NodePortView ports) {
    t.setNodePorts(ports);
};

enum class PortRole
{
    Subscription,
    Publication,
    Client,
    Server
};

template <size_t N>
consteval std::span<const CyphalPortID> makePortSpan(const std::array<CyphalPortID, N>& arr)
{
    if constexpr (N == 0)
        return {};
    else
        return std::span<const CyphalPortID>{arr};
}

template <PortRole Role, typename T>
consteval std::span<const CyphalPortID> getTaskPorts()
{
    using TaskT = std::remove_cvref_t<T>;
    if constexpr (Role == PortRole::Subscription && HasSubscriptions<TaskT>)
        return std::span<const CyphalPortID>{TaskT::subscriptions};
    else if constexpr (Role == PortRole::Publication && HasPublications<TaskT>)
        return std::span<const CyphalPortID>{TaskT::publications};
    else if constexpr (Role == PortRole::Client && HasClients<TaskT>)
        return std::span<const CyphalPortID>{TaskT::clients};
    else if constexpr (Role == PortRole::Server && HasServers<TaskT>)
        return std::span<const CyphalPortID>{TaskT::servers};
    else
        return {};
}

template <PortRole Role, typename... Tasks>
consteval size_t countUniquePorts()
{
    constexpr size_t max_ports = (getTaskPorts<Role, Tasks>().size() + ... + 0);
    std::array<CyphalPortID, (max_ports > 0 ? max_ports : 1)> buf{};
    size_t count = 0;

    auto add_from = [&](std::span<const CyphalPortID> ports) {
        for (CyphalPortID id : ports)
        {
            bool found = false;
            for (size_t i = 0; i < count; ++i)
            {
                if (buf[i] == id)
                {
                    found = true;
                    break;
                }
            }
            if (!found)
                buf[count++] = id;
        }
    };

    (add_from(getTaskPorts<Role, Tasks>()), ...);
    return count;
}

template <PortRole Role, typename... Tasks>
consteval auto collectUniquePorts()
{
    constexpr size_t unique_count = countUniquePorts<Role, Tasks...>();
    std::array<CyphalPortID, unique_count> result{};
    size_t count = 0;

    auto add_from = [&](std::span<const CyphalPortID> ports) {
        for (CyphalPortID id : ports)
        {
            bool found = false;
            for (size_t i = 0; i < count; ++i)
            {
                if (result[i] == id)
                {
                    found = true;
                    break;
                }
            }
            if (!found)
                result[count++] = id;
        }
    };

    (add_from(getTaskPorts<Role, Tasks>()), ...);
    std::sort(result.begin(), result.end());
    return result;
}

constexpr bool containsPort(std::span<const CyphalPortID> ports, CyphalPortID port)
{
    for (CyphalPortID p : ports)
    {
        if (p == port)
            return true;
    }
    return false;
}

template <typename T>
concept ValidTaskPorts =
    (!requires { requires std::remove_cvref_t<T>::expects_subscriptions; } || HasSubscriptions<T>) &&
    (!requires { requires std::remove_cvref_t<T>::expects_publications;  } || HasPublications<T>)  &&
    (!requires { requires std::remove_cvref_t<T>::expects_clients;       } || HasClients<T>)       &&
    (!requires { requires std::remove_cvref_t<T>::expects_servers;       } || HasServers<T>);

template <typename T>
consteval bool validateTaskPorts()
{
    using CleanT = std::remove_cvref_t<T>;
    if constexpr (requires { requires CleanT::expects_subscriptions; })
        static_assert(HasSubscriptions<CleanT>, "TaskFromBuffer / TaskPublishReceive must declare static constexpr subscriptions");
    if constexpr (requires { requires CleanT::expects_publications; })
        static_assert(HasPublications<CleanT>, "TaskWithPublication / TaskPublishReceive must declare static constexpr publications");
    if constexpr (requires { requires CleanT::expects_clients; })
        static_assert(HasClients<CleanT>, "TaskForClient must declare static constexpr clients");
    if constexpr (requires { requires CleanT::expects_servers; })
        static_assert(HasServers<CleanT>, "TaskForServer must declare static constexpr servers");
    return true;
}

#endif /* INC_TASKTRAITS_HPP_ */