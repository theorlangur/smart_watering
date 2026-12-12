#include "watering_scheduler.hpp"

#include <iterator>
#include <nrf_general/lib_msgq_typed.hpp>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(scheduler, LOG_LEVEL_INF);

namespace scheduler
{
    int setup_task()
    {
	return 0;
    }
}
