/* Kernel e UART simulados (tempo virtual em ms). Cada harness fornece
 * sim_tick() (avanca 1 ms e injeta dados) e sim_alimenta() (K_FOREVER). */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/drivers/uart.h>

#include "sim.h"

const struct device sim_uart;
uint32_t sim_agora;
FILE *sim_saida[2];
static uart_irq_callback_user_data_t cb;
static void *cb_ud;
static const uint8_t *rx_p;
static size_t rx_n;

static void escreve(const char *s, size_t n)
{
	for (int i = 0; i < 2; i++) {
		if (sim_saida[i]) {
			fwrite(s, 1, n, sim_saida[i]);
		}
	}
}

void sim_recebe(const void *dados, size_t n) /* PC envia bytes -> gera a "interrupcao" */
{
	rx_p = dados;
	rx_n = n;
	if (cb) {
		cb(&sim_uart, cb_ud);
	}
	rx_n = 0;
}

bool device_is_ready(const struct device *d) { (void)d; return true; }
int uart_irq_update(const struct device *d) { (void)d; return 1; }
int uart_err_check(const struct device *d) { (void)d; return 0; }
int uart_irq_rx_ready(const struct device *d) { (void)d; return rx_n > 0; }
int uart_fifo_read(const struct device *d, uint8_t *b, int n)
{
	(void)d;
	if (rx_n == 0 || n < 1) {
		return 0;
	}
	*b = *rx_p++;
	rx_n--;
	return 1;
}
/* "\r\n" vira "\n"; um '\r' solto aparece como <CR> para ficar visivel */
void uart_poll_out(const struct device *d, unsigned char c)
{
	static bool cr_pendente;
	char ch = (char)c;

	(void)d;
	if (cr_pendente && c != '\n') {
		escreve("<CR>", 4);
	}
	cr_pendente = (c == '\r');
	if (!cr_pendente) {
		escreve(&ch, 1);
	}
}
int uart_irq_callback_user_data_set(const struct device *d, uart_irq_callback_user_data_t f,
				    void *ud)
{
	(void)d;
	cb = f;
	cb_ud = ud;
	return 0;
}
void uart_irq_rx_enable(const struct device *d) { (void)d; }

void sim_printk(const char *fmt, ...)
{
	char buf[512];
	va_list ap;

	va_start(ap, fmt);
	int n = vsnprintf(buf, sizeof(buf), fmt, ap);

	va_end(ap);
	escreve(buf, (size_t)n);
}

int k_msgq_put(struct k_msgq *q, const void *d, k_timeout_t t)
{
	(void)t;
	if (q->n == q->max) {
		return -ENOMSG;
	}
	memcpy(q->buf + ((q->ini + q->n) % q->max) * q->sz, d, q->sz);
	q->n++;
	return 0;
}

int k_msgq_get(struct k_msgq *q, void *d, k_timeout_t t)
{
	if (q->n == 0 && t.ms < 0) {
		while (q->n == 0 && sim_alimenta()) {
		}
	} else {
		for (int32_t i = 0; q->n == 0 && i < t.ms; i++) {
			sim_tick();
		}
	}
	if (q->n == 0) {
		return t.ms == 0 ? -ENOMSG : -EAGAIN;
	}
	memcpy(d, q->buf + q->ini * q->sz, q->sz);
	q->ini = (q->ini + 1) % q->max;
	q->n--;
	return 0;
}

void k_msgq_purge(struct k_msgq *q) { q->n = 0; }
uint32_t k_uptime_get_32(void) { return sim_agora; }
int32_t k_msleep(int32_t ms)
{
	for (int32_t i = 0; i < ms; i++) {
		sim_tick();
	}
	return 0;
}
