#pragma once
#include <zephyr/kernel.h>
struct device { int id; };
extern const struct device sim_uart;
#define DT_CHOSEN(x) 0
#define DEVICE_DT_GET(x) (&sim_uart)
bool device_is_ready(const struct device *d);
