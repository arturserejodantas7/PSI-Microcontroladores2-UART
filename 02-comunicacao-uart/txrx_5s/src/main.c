/*
 * Etapa 2 (Aula 10) - alternancia TX/RX de 5 s na UART, por interrupcao e fila.
 *
 * Baseado no comportamento do exemplo oficial "async_api" (blocos de pacotes
 * enviados em loop + recepcao com impressao em HEX/ASCII). Os drivers de UART
 * da KL25Z no Zephyr (uart_mcux_lpsci e uart_mcux) so suportam a API por
 * interrupcao (SERIAL_SUPPORT_INTERRUPT, sem SERIAL_SUPPORT_ASYNC), por isso
 * a parte "assincrona" foi feita com ISR + k_msgq:
 *   - janela TX (5 s): envia N_PACOTES pacotes;
 *   - janela RX (5 s): a ISR coloca cada byte na fila; o laco principal junta
 *     os bytes ate um silencio de 20 ms e imprime em HEX e ASCII.
 * O tempo de cada fase e impresso em ms para conferir os 5 s (CT3).
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/printk.h>

#define FASE_MS     5000
#define N_PACOTES   3
#define TAM_PACOTE  5
#define SILENCIO_MS 20
#define TAM_BLOCO   64

static const struct device *const uart = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

K_MSGQ_DEFINE(fila_rx, sizeof(uint8_t), 256, 1);
static atomic_t rx_habilitado;

static void uart_isr(const struct device *dev, void *user_data)
{
	uint8_t c;

	ARG_UNUSED(user_data);
	if (!uart_irq_update(dev)) {
		return;
	}
	(void)uart_err_check(dev);
	if (!uart_irq_rx_ready(dev)) {
		return;
	}
	while (uart_fifo_read(dev, &c, 1) == 1) {
		if (atomic_get(&rx_habilitado)) {
			(void)k_msgq_put(&fila_rx, &c, K_NO_WAIT); /* fila cheia: descarta */
		}
	}
}

static void imprime_bloco(const uint8_t *b, int n)
{
	printk("UART callback: RX_RDY\nData (HEX):");
	for (int i = 0; i < n; i++) {
		printk(" %02X", b[i]);
	}
	printk("\nData (ASCII): ");
	for (int i = 0; i < n; i++) {
		printk("%c", (b[i] >= 0x20 && b[i] < 0x7f) ? b[i] : '.');
	}
	printk("\n");
}

static void fase_tx(int loop)
{
	printk("\n[%u ms] Loop %d:\nSending %d packets (packet size: %d)\n", k_uptime_get_32(),
	       loop, N_PACOTES, TAM_PACOTE);
	for (int i = 0; i < N_PACOTES; i++) {
		printk("Packet: %d\n", i);
	}
}

static void fase_rx(uint32_t fim)
{
	uint8_t bloco[TAM_BLOCO];
	int n = 0;
	uint8_t c;

	k_msgq_purge(&fila_rx);
	atomic_set(&rx_habilitado, 1);
	printk("[%u ms] RX is now enabled\n", k_uptime_get_32());

	while ((int32_t)(fim - k_uptime_get_32()) > 0) {
		if (k_msgq_get(&fila_rx, &c, K_MSEC(SILENCIO_MS)) == 0) {
			bloco[n++] = c;
			if (n < TAM_BLOCO) {
				continue;
			}
		}
		if (n > 0) { /* silencio de 20 ms ou bloco cheio */
			imprime_bloco(bloco, n);
			n = 0;
		}
	}
	atomic_set(&rx_habilitado, 0);
	if (n > 0) {
		imprime_bloco(bloco, n);
	}
	printk("[%u ms] RX is now disabled\n", k_uptime_get_32());
}

int main(void)
{
	if (!device_is_ready(uart)) {
		printk("UART nao esta pronta\n");
		return 0;
	}
	if (uart_irq_callback_user_data_set(uart, uart_isr, NULL) < 0) {
		printk("UART sem suporte a interrupcao\n");
		return 0;
	}
	uart_irq_rx_enable(uart);

	uint32_t t = k_uptime_get_32();

	for (int loop = 0;; loop++) {
		fase_tx(loop);
		t += FASE_MS;
		k_msleep((int32_t)(t - k_uptime_get_32())); /* TX ocupa a janela de 5 s */
		t += FASE_MS;
		fase_rx(t);
	}
	return 0;
}
