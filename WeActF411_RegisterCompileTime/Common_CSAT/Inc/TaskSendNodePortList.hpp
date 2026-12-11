#ifndef INC_TASKSENDNODEPORTLIST_HPP_
#define INC_TASKSENDNODEPORTLIST_HPP_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>

#include "Task.hpp"
#include "task_traits.hpp"
#include "Logger.hpp"

#include "cyphal_subscriptions.hpp"
#include "nunavut_assert.h"
#include "uavcan/node/port/List_1_0.h"

template <typename... Adapters>
class TaskSendNodePortList : public TaskWithPublication<Adapters...>
{
public:
    static constexpr std::array<CyphalPortID, 1> publications{
        uavcan_node_port_List_1_0_FIXED_PORT_ID_
    };

    TaskSendNodePortList() = delete;

    // Compile-time NodePortView constructor (for direct unit tests)
    TaskSendNodePortList(NodePortView ports,
                         uint32_t interval,
                         uint32_t tick,
                         CyphalTransferID transfer_id,
                         std::tuple<Adapters...> &adapters)
        : TaskWithPublication<Adapters...>(interval, tick, transfer_id, adapters), ports_(ports)
    {
    }

    // Auto-injected constructor (used inside ServiceManager)
    TaskSendNodePortList(uint32_t interval,
                         uint32_t tick,
                         CyphalTransferID transfer_id,
                         std::tuple<Adapters...> &adapters)
        : TaskWithPublication<Adapters...>(interval, tick, transfer_id, adapters)
    {
    }

    void setNodePorts(NodePortView ports) { ports_ = ports; }

    void handleTask();

private:
    static void populateFromPortView(uavcan_node_port_List_1_0 &data, NodePortView ports)
    {
        const size_t sub_count = std::min<size_t>(
            ports.subscriptions.size(),
            uavcan_node_port_SubjectIDList_1_0_sparse_list_ARRAY_CAPACITY_);
        data.subscribers.sparse_list.count = sub_count;
        for (size_t i = 0; i < sub_count; ++i)
        {
            data.subscribers.sparse_list.elements[i].value = ports.subscriptions[i];
        }
        uavcan_node_port_SubjectIDList_1_0_select_sparse_list_(&data.subscribers);

        const size_t pub_count = std::min<size_t>(
            ports.publications.size(),
            uavcan_node_port_SubjectIDList_1_0_sparse_list_ARRAY_CAPACITY_);
        data.publishers.sparse_list.count = pub_count;
        for (size_t i = 0; i < pub_count; ++i)
        {
            data.publishers.sparse_list.elements[i].value = ports.publications[i];
        }
        uavcan_node_port_SubjectIDList_1_0_select_sparse_list_(&data.publishers);

        std::memset(data.clients.mask_bitpacked_, 0, sizeof(data.clients.mask_bitpacked_));
        for (CyphalPortID id : ports.clients)
        {
            nunavutSetBit(data.clients.mask_bitpacked_, sizeof(data.clients.mask_bitpacked_), static_cast<size_t>(id), true);
        }

        std::memset(data.servers.mask_bitpacked_, 0, sizeof(data.servers.mask_bitpacked_));
        for (CyphalPortID id : ports.servers)
        {
            nunavutSetBit(data.servers.mask_bitpacked_, sizeof(data.servers.mask_bitpacked_), static_cast<size_t>(id), true);
        }
    }

private:
    NodePortView ports_{};
};

template <typename... Adapters>
void TaskSendNodePortList<Adapters...>::handleTask()
{
    uavcan_node_port_List_1_0 data{};
    populateFromPortView(data, ports_);

    log(LOG_LEVEL_DEBUG, "TaskSendNodePortList \r\n");

    constexpr size_t PAYLOAD_SIZE = uavcan_node_port_List_1_0_SERIALIZATION_BUFFER_SIZE_BYTES_;
    uint8_t payload[PAYLOAD_SIZE];

    TaskWithPublication<Adapters...>::publish(
        PAYLOAD_SIZE, payload, &data,
        reinterpret_cast<int8_t (*)(const void *const, uint8_t *const, size_t *const)>(uavcan_node_port_List_1_0_serialize_),
        publications[0]);
}

static_assert(containsMessageByPortIdCompileTime<uavcan_node_port_List_1_0_FIXED_PORT_ID_>(),
              "uavcan_node_port_List_1_0_FIXED_PORT_ID_ must be in CYPHAL_MESSAGES");

#endif /* INC_TASKSENDNODEPORTLIST_HPP_ */
