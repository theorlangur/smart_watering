#ifndef ENERGY_TRACKING_TASK_HPP_
#define ENERGY_TRACKING_TASK_HPP_

#include <cstdint>
#include <variant>

namespace energy_tracking
{
    struct balance_t
    {
        float harvested;//J
        float consumed;//J
        uint32_t duration_s;//seconds
    };

    struct deficite_t: balance_t
    {
    };

    struct proficite_t: balance_t
    {
    };

    //regularly reported statistics
    struct stat_t
    {
        float harvested;//J
        float consumed;//J
    };

    struct voltage_t
    {
        float voltage;
    };

    struct low_storage_voltage_t: voltage_t
    {
    };

    struct low_source_voltage_t: voltage_t
    {
    };

    using signal_t = std::variant<deficite_t, proficite_t, stat_t, low_storage_voltage_t, low_source_voltage_t>;
    using signal_callback_t = void(*)(signal_t);

    struct config_t
    {
    };

    int setup_task(signal_callback_t cb);
    float get_source_voltage();
    float get_storage_voltage();
}
#endif
