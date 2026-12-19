#include "energy_tracking_task.hpp"

#include <iterator>
#include <nrf_general/lib_msgq_typed.hpp>
#include <optional>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/sensor/aem13921.hpp>

LOG_MODULE_REGISTER(energy_tracking, LOG_LEVEL_INF);

namespace energy_tracking
{
    static config_t g_Cfg{};
    static constexpr uint8_t windows_count_per_measurement_period = 100;
    static constexpr float period_duration = 0.233f * windows_count_per_measurement_period;
    static constexpr float src1_apm_factor = 6.3566e-9;
    static constexpr float load_apm_factor = 5.7613e-9;
    static constexpr float voltage_hysteresis = 0.05;

    //static const struct gpio_dt_spec aem13921_irq = GPIO_DT_SPEC_GET(DT_NODELABEL(i2c_irq), gpios);
    static const struct device *const aem13921_dev = DEVICE_DT_GET(DT_NODELABEL(aem13921));

    static stat_t g_EnergyStatsTotal{};
    static stat_t g_LastEnergyStatsOverReportingPeriod{};
    static uint32_t g_LastEnergyStatsAccumulatedPeriods = 0;
    static voltage_stat_t g_LastMeasuredVoltage = {};
    static bool g_LastLowSrcVoltage = false;
    static bool g_LastLowStorageVoltage = false;

    static void do_read_voltage(struct k_work *work);
    static void do_read_energy(struct k_work *work);
    K_WORK_DELAYABLE_DEFINE(read_voltage_work, do_read_voltage);
    K_WORK_DELAYABLE_DEFINE(read_energy_work, do_read_energy);

    std::optional<bool> is_low_voltage(float v, float lowThreshold, bool &prevState)
    {
	if (!prevState && v < (lowThreshold - voltage_hysteresis))
	{
	    prevState = true;
	    return prevState;
	}
	else if (prevState && v > (lowThreshold + voltage_hysteresis))
	{
	    prevState = false;
	    return prevState;
	}
	return std::nullopt;
    }

    void do_read_voltage(struct k_work *work)
    {
	voltage_stat_t stats{0, 0};
	auto res = epeas::aem1392x_get_src_voltage(aem13921_dev, epeas::src_t::_1);
	if (res) 
	{
	    stats.src = *res;
	    if (auto r = is_low_voltage(stats.src, g_Cfg.low_src_voltage_threshold, g_LastLowSrcVoltage); r && *r)
		g_Cfg.cb(low_source_voltage_t{stats.src});
	}
	res = epeas::aem1392x_get_storage_voltage(aem13921_dev);
	if (res) 
	{
	    stats.storage = *res;
	    if (auto r = is_low_voltage(stats.storage, g_Cfg.low_storage_voltage_threshold, g_LastLowStorageVoltage); r && *r)
		g_Cfg.cb(low_storage_voltage_t{stats.storage});
	}

	g_LastMeasuredVoltage = stats;

	g_Cfg.cb(stats);
	k_work_reschedule(&read_voltage_work, K_MSEC(g_Cfg.voltage_period * 1000));
    }

    void do_read_energy(struct k_work *work)
    {
	auto res = epeas::aem1392x_get_collected_energy_src1(aem13921_dev, true);
	if (res)
	{
	    g_EnergyStatsTotal.harvested += (*res).energy;
	    g_LastEnergyStatsAccumulatedPeriods = (*res).periods;
	    g_LastEnergyStatsOverReportingPeriod.harvested = (*res).energy;
	}
	res = epeas::aem1392x_get_collected_energy_load(aem13921_dev, true);
	if (res)
	{
	    g_EnergyStatsTotal.consumed += (*res).energy;
	    g_LastEnergyStatsAccumulatedPeriods = (*res).periods;
	    g_LastEnergyStatsOverReportingPeriod.consumed = (*res).energy;
	}

	g_Cfg.cb(energy_period_stat_t{g_LastEnergyStatsOverReportingPeriod, g_LastEnergyStatsAccumulatedPeriods * period_duration});

	k_work_reschedule(&read_energy_work, K_MSEC(g_Cfg.stat_period * 1000));
    }

    int setup_task(config_t cfg)
    {
	if (!cfg.cb)
	    return -EINVAL;//callback must be provided
	g_Cfg = cfg;
	k_work_init_delayable(&read_voltage_work, do_read_voltage);
	k_work_init_delayable(&read_energy_work, do_read_energy);

	auto res = epeas::aem1392x_start_energy_tracking(aem13921_dev, 
		{
		    .mode = epeas::apm_mode_t::PowerMeter, 
		    .period = windows_count_per_measurement_period/*~20s*/
		    , .src1_alpha_factor = src1_apm_factor
		    , .load_alpha_factor = load_apm_factor
		});
	if (!res)
	    return res.error();

	k_work_reschedule(&read_voltage_work, K_MSEC(g_Cfg.voltage_period * 1000));
	k_work_reschedule(&read_energy_work, K_MSEC(g_Cfg.stat_period * 1000));
	return 0;
    }

    float get_source_voltage()
    {
	return g_LastMeasuredVoltage.src;
    }

    float get_storage_voltage()
    {
	return g_LastMeasuredVoltage.storage;
    }
}
