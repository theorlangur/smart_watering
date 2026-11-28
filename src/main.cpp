/*
 * Copyright (c) 2023, Meta
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "lib_misc_helpers.hpp"
#define FORCE_FMT
#undef PRINTF_FUNC
#define PRINTF_FUNC(...) printk(__VA_ARGS__)

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/settings/settings.h>
//#include <dk_buttons_and_leds.h>
//#include <nrf_general/led.h>

//#include <zephyr/drivers/sensor.h>
//#include <zephyr/drivers/sensor/ens160.h>

#include <zephyr/drivers/hwinfo.h>
#include <zephyr/drivers/watchdog.h>
#include <zephyr/storage/flash_map.h>
#include "usb_uart.hpp"
#include "threads_snapshot.hpp"
#include "partition_basic.hpp"
#include "soil_task.hpp"
#include "pump_and_pressure_task.hpp"
#include "zigbee.hpp"


#include <zephyr/logging/log.h>
#include <zephyr/drivers/sensor/aem13921.hpp>

#include <atomic>

//extern "C"{
//#include <zephyr/debug/coredump.h>
//
//void nrf_flash_skip_sync(bool skip);
//}

constexpr bool kDebug = false;

#define BREADCRUMBS_PARTITION		breadcrumbs_partition
#define BREADCRUMBS_PARTITION_ID	FIXED_PARTITION_ID(BREADCRUMBS_PARTITION)

LOG_MODULE_REGISTER(main_log, LOG_LEVEL_INF);


/**********************************************************************/
/* For testing purposes                                               */
/**********************************************************************/

static const struct gpio_dt_spec btn0 = GPIO_DT_SPEC_GET(DT_NODELABEL(button0), gpios);
static const struct gpio_dt_spec btn1 = GPIO_DT_SPEC_GET(DT_NODELABEL(button1), gpios);
static const struct gpio_dt_spec btn2 = GPIO_DT_SPEC_GET(DT_NODELABEL(button2), gpios);

static struct gpio_callback btn0_cb_data;
static struct gpio_callback aem_cb_data;
static struct k_work test_measure_soil_work;

void measure_soil_handler(soil::soil_result_t *pResults, size_t count, uint32_t mask, void *pUserArg)
{
    for(size_t i = 0; i < count; ++i)
    {
	if (mask & (1 << i))
	{
	    auto &r = pResults[i];
	    if (r)
	    {
		LOG_INF("soil%d: %.2f%%", (int)i, double(*r));
	    }else
	    {
		LOG_INF("soil%d: %d (%s)", (int)i, r.error(), strerror(r.error()));
	    }
	}
    }
}

bool dump_aem_info = false;
static struct k_work btn0_work;
static void btn0_work_handler(struct k_work *work)
{
    LOG_INF("button press registered");
    dump_aem_info = true;
}

static void btn0_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    /* Defer PM state change out of interrupt context */
    //soil::run_measurements({.soil_sensors_mask = 0b0111, .callback = measure_soil_handler});
    //pump::command(pump::start_t{.duration = 10000, .power_percentage = 80}, nullptr, nullptr);
    pump::command(pump::pressure_measure_t{}, nullptr, nullptr);
    k_work_submit(&btn0_work);
}


void on_pressure_measured(float level_percentage)
{
    LOG_INF("Received pressure measurement: %.2f", level_percentage);
}

static const struct device *const aem13921_dev = DEVICE_DT_GET(DT_NODELABEL(aem13921));

size_t dbg_dump_aem13921_status(epeas::status_t s, char *buf, size_t sz)
{
    size_t used_len = 0;
    char *p = buf;
    auto add_flag = [&](bool f, std::string_view v)
    {
	if (f && (used_len + v.size() + 1) <= sz)
	{
	    strcpy(p, v.data());
	    p += v.size();
	    used_len += v.size();
	}
    };
    add_flag(s.bits.ovdischarge, "ovdis; ");
    add_flag(s.bits.charge_ready, "chrdy; ");
    add_flag(s.bits.overcharge, "ovch; ");
    add_flag(s.bits.src1_low, "s1low; ");
    add_flag(s.bits.src2_low, "s2low; ");
    add_flag(s.bits.charger_5v_connected, "ch5v; ");
    add_flag(s.bits.temp_cold_charge, "t_cold_ch; ");
    add_flag(s.bits.temp_hot_charge, "t_hot_ch; ");
    add_flag(s.bits.temp_cold_dis, "t_cold_dis; ");
    add_flag(s.bits.temp_hot_discharge, "t_hot_dis; ");
    return used_len;
}

int main(void)
{
    //static_assert(atomic_state_t::is_always_lock_free);
    //disable_hw_wdt();

    //usb_uart::setup();
    //LOG_INF("aem13921 test: %d", aem13921_hello());
    soil::setup_task();
    pump::setup_task(on_pressure_measured);
    zb::setup();

    int err = settings_subsys_init();
    uint8_t v;
    err = epeas::aem1392x_get_version(aem13921_dev, &v);
    LOG_INF("aem13921 test: %d, %d", err, v);

    auto res = epeas::aem1392x_get_src_regulation(aem13921_dev, epeas::src_t::_1);
    if (!res)
    {
	LOG_INF("aem13921 test@: %d", res.error());
    }

    k_work_init(&btn0_work, btn0_work_handler);

    err = gpio_pin_configure_dt(&btn0, GPIO_INPUT);
    if (err < 0) 
	LOG_INF("btn0 cfg: %d (%s)", err, strerror(err));
    err = gpio_pin_interrupt_configure_dt(&btn0, GPIO_INT_EDGE_TO_INACTIVE);
    if (err < 0)
	LOG_INF("btn0 int cfg: %d (%s)", err, strerror(err));
    gpio_init_callback(&btn0_cb_data, btn0_isr, BIT(btn0.pin));
    err = gpio_add_callback(btn0.port, &btn0_cb_data);
    if (err < 0)
	LOG_INF("btn0 cb: %d (%s)", err, strerror(err));

    printk("main\r\n");

    while (1) {
	k_msleep(1000);
    }

    return 0;
}

