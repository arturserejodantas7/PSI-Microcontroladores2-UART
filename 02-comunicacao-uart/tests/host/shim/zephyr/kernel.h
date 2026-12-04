/* Shim minimo da API do Zephyr para rodar o main.c real no PC (simulacao). */
#pragma once
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ARG_UNUSED(x) (void)(x)
typedef struct { int32_t ms; } k_timeout_t;
#define K_MSEC(x) ((k_timeout_t){(x)})
#define K_NO_WAIT ((k_timeout_t){0})
#define K_FOREVER ((k_timeout_t){-1})

struct k_msgq { size_t sz; uint32_t max; char *buf; uint32_t ini, n; };
#define K_MSGQ_DEFINE(nm, s, c, a) \
	static char nm##_buf[(s) * (c)]; struct k_msgq nm = {(s), (c), nm##_buf, 0, 0}

int k_msgq_put(struct k_msgq *q, const void *d, k_timeout_t t);
int k_msgq_get(struct k_msgq *q, void *d, k_timeout_t t);
void k_msgq_purge(struct k_msgq *q);
uint32_t k_uptime_get_32(void);
int32_t k_msleep(int32_t ms);
void sim_printk(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#define printk(...) sim_printk(__VA_ARGS__)
