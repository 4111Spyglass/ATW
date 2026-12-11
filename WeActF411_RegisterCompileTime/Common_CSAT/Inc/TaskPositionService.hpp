#ifndef INC_TASKPOSITIONSERVICE_HPP_
#define INC_TASKPOSITIONSERVICE_HPP_

#include <cstring>
#include <chrono>
#include <cstdint>
#include <array>

#include "Task.hpp"
#include "Logger.hpp"
#include "au.hpp"
#include "PositionService.hpp"

#include "cyphal_subscriptions.hpp"
#include "nunavut_assert.h"
#include "_4111Spyglass.h"
#include "_4111spyglass/sat/solution/PositionSolution_0_1.h"


template <typename Tracker, typename... Adapters>
class TaskPositionService : public TaskWithPublication<Adapters...>
{
public:
    TaskPositionService() = delete;
    TaskPositionService(Tracker &tracker, uint32_t interval, uint32_t tick, CyphalTransferID transfer_id, std::tuple<Adapters...> &adapters) : TaskWithPublication<Adapters...>(interval, tick, transfer_id, adapters), tracker_(tracker) {}

    void handleTask();

public:
static constexpr auto publications = std::to_array<CyphalPortID>({
    _4111spyglass_sat_solution_PositionSolution_0_1_PORT_ID_
});


private:
    Tracker &tracker_;
};

template <typename Tracker, typename... Adapters>
void TaskPositionService<Tracker, Adapters...>::handleTask()
{
    PositionSolution solution = tracker_.predict();

    _4111spyglass_sat_solution_PositionSolution_0_1 data;
    data.timestamp.microsecond = solution.timestamp.in(au::micro(au::seconds));
    data.position_ecef.meter[0] = solution.position[0].in(au::metersInEcefFrame);
    data.position_ecef.meter[1] = solution.position[1].in(au::metersInEcefFrame);
    data.position_ecef.meter[2] = solution.position[2].in(au::metersInEcefFrame);
    data.velocity_ecef.meter_per_second[0] = solution.velocity[0].in(au::metersPerSecondInEcefFrame);
    data.velocity_ecef.meter_per_second[1] = solution.velocity[1].in(au::metersPerSecondInEcefFrame);
    data.velocity_ecef.meter_per_second[2] = solution.velocity[2].in(au::metersPerSecondInEcefFrame);
    data.acceleration_ecef.meter_per_second_per_second[0] = solution.acceleration[0].in(au::metersPerSecondSquaredInEcefFrame);
    data.acceleration_ecef.meter_per_second_per_second[1] = solution.acceleration[1].in(au::metersPerSecondSquaredInEcefFrame);
    data.acceleration_ecef.meter_per_second_per_second[2] = solution.acceleration[2].in(au::metersPerSecondSquaredInEcefFrame);
    data.valid_position = solution.has_valid(PositionSolution::Validity::POSITION);
    data.valid_velocity = solution.has_valid(PositionSolution::Validity::VELOCITY);
    data.valid_acceleration = solution.has_valid(PositionSolution::Validity::ACCELERATION);

    log(LOG_LEVEL_DEBUG, "TaskPositionService %f %f %f\r\n", data.position_ecef.meter[0], data.position_ecef.meter[1], data.position_ecef.meter[2]);

    constexpr size_t PAYLOAD_SIZE = _4111spyglass_sat_solution_PositionSolution_0_1_SERIALIZATION_BUFFER_SIZE_BYTES_;
    uint8_t payload[PAYLOAD_SIZE];

    TaskPositionService<Tracker, Adapters...>::publish(PAYLOAD_SIZE, payload, &data,
                                                       reinterpret_cast<int8_t (*)(const void *const, uint8_t *const, size_t *const)>(_4111spyglass_sat_solution_PositionSolution_0_1_serialize_),
                                                       publications[0]);
}

static_assert(containsMessageByPortIdCompileTime<_4111spyglass_sat_solution_PositionSolution_0_1_PORT_ID_>(),
              "_4111spyglass_sat_solution_PositionSolution_0_1_PORT_ID_ must be in CYPHAL_MESSAGES");

#endif // INC_TASKPOSITIONSERVICE_HPP_
