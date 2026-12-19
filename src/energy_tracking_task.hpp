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

    struct energy_period_stat_t
    {
        stat_t energy;
        float duration;//seconds
    };

    struct voltage_t
    {
        float voltage;
    };

    struct low_storage_voltage_t: voltage_t{};
    struct low_source_voltage_t: voltage_t{};
    struct voltage_stat_t
    {
        float src;
        float storage;
    };

    using signal_t = std::variant<
        deficite_t, 
        proficite_t, 
        energy_period_stat_t, 
        low_storage_voltage_t, 
        low_source_voltage_t,
        voltage_stat_t 
    >;
    using signal_callback_t = void(*)(signal_t);

    struct config_t
    {
        signal_callback_t cb;
        uint32_t stat_period = 60 * 10;//seconds
        uint32_t voltage_period = 60;//seconds
        float low_src_voltage_threshold = 0.4f;
        float low_storage_voltage_threshold = 3.f;
    };

    int setup_task(config_t cfg);
    float get_source_voltage();
    float get_storage_voltage();
}
#endif
