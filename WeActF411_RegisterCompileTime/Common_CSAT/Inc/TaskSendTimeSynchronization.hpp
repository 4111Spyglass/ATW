#ifndef INC_TASKSENDTIMESYNCHRONIZATION_HPP_
#define INC_TASKSENDTIMESYNCHRONIZATION_HPP_

#include "Task.hpp"
#include "TimeUtils.hpp"

#ifdef __arm__
#include "usb_device.h"
#include "usbd_cdc_if.h"
#elif __x86_64__
#include "mock_hal.h"
#endif

#include "nunavut_assert.h"
#include "uavcan/time/Synchronization_1_0.h"

template <typename... Adapters>
class TaskSendTimeSynchronization : public TaskWithPublication<Adapters...>
{
public:
    TaskSendTimeSynchronization() = delete;
    TaskSendTimeSynchronization(RTC_HandleTypeDef *hrtc, uint32_t interval, uint32_t tick, CyphalTransferID transfer_id, std::tuple<Adapters...> &adapters) : TaskWithPublication<Adapters...>(interval, tick, transfer_id, adapters), hrtc_(hrtc), previous_microseconds_(0) {}

    void handleTask();

public:
    static constexpr auto publishers = std::to_array<CyphalPortID>({
        uavcan_time_Synchronization_1_0_FIXED_PORT_ID_
    });

private:
    RTC_HandleTypeDef *hrtc_;
    uint64_t previous_microseconds_;
};

template <typename... Adapters>
void TaskSendTimeSynchronization<Adapters...>::handleTask()
{
    struct TimeUtils::RTCDateTimeSubseconds rtc;
    HAL_RTC_GetTime(hrtc_, &rtc.time, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(hrtc_, &rtc.date, RTC_FORMAT_BIN);

    uavcan_time_Synchronization_1_0 data = {
        .previous_transmission_timestamp_microsecond = previous_microseconds_};

    constexpr size_t PAYLOAD_SIZE = uavcan_time_Synchronization_1_0_SERIALIZATION_BUFFER_SIZE_BYTES_;
    uint8_t payload[PAYLOAD_SIZE];

    TaskWithPublication<Adapters...>::publish(PAYLOAD_SIZE, payload, &data,
                                              reinterpret_cast<int8_t (*)(const void *const, uint8_t *const, size_t *const)>(uavcan_time_Synchronization_1_0_serialize_),
                                              publishers[0]);
    std::chrono::milliseconds milliseconds = TimeUtils::from_rtc(rtc, hrtc_->Init.SynchPrediv);
    previous_microseconds_ = 1000U * static_cast<uint64_t>(milliseconds.count());
}

#endif /* INC_TASKSENDTIMESYNCHRONIZATION_HPP_ */
