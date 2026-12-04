/*
 * Aula 12 - Sincronismo, deteccao de colisao e integridade (FRDM-KL25Z)
 *
 * As duas placas gravam o MESMO firmware. Quem aperta o botao comeca
 * transmitindo; a outra recebe o SYNC e comeca recebendo. Depois as duas
 * alternam janelas de 5 s (TX / RX).
 *
 * Ligacoes (ver boards/frdm_kl25z.overlay):
 *   enlace  UART2: TX = PTE22, RX = PTE23  (TX de uma -> RX da outra, cruzado)
 *   botao   PTD4 (D2) -> botao -> GND      (pull-up interno)
 *   GND comum entre as placas
 * UART0 (USB/OpenSDA) fica livre para o log em 115200 bps.
 *
 * LED RGB (estado):
 *   azul piscando = ocioso (aguardando botao/SYNC)   azul    = janela TX
 *   verde         = janela RX                         branco  = msg recebida ok
 *   vermelho      = colisao detectada (espera)        amarelo = canal ocupado
 *   magenta       = mensagem recebida corrompida (modo 3)
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/printk.h>

#include "maquina.h"

static const struct device *const link_dev = DEVICE_DT_GET(DT_ALIAS(link_uart));
static const struct gpio_dt_spec led_r = GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios);
static const struct gpio_dt_spec led_g = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec led_b = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
static const struct gpio_dt_spec botao = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios);

K_MSGQ_DEFINE(fila_rx, sizeof(uint8_t), 256, 1);
static atomic_t ultimo_rx;
static atomic_t botao_pedido;
static uint32_t botao_ult;
static struct gpio_callback botao_cb;

/* ---------- interrupcoes ---------- */

static void link_isr(const struct device *dev, void *user_data)
{
	uint8_t c;

	ARG_UNUSED(user_data);
	if (!uart_irq_update(dev)) {
		return;
	}
	(void)uart_err_check(dev); /* limpa overrun para a UART nao travar */
	if (!uart_irq_rx_ready(dev)) {
		return;
	}
	while (uart_fifo_read(dev, &c, 1) == 1) {
		(void)k_msgq_put(&fila_rx, &c, K_NO_WAIT);
		atomic_set(&ultimo_rx, (atomic_val_t)k_uptime_get_32());
	}
}

static void botao_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	uint32_t agora = k_uptime_get_32();

	ARG_UNUSED(dev);
	ARG_UNUSED(cb);
	ARG_UNUSED(pins);
	if (agora - botao_ult > 250) { /* debounce */
		botao_ult = agora;
		atomic_set(&botao_pedido, 1);
	}
}

/* ---------- hal da maquina de estados ---------- */

static uint32_t h_agora(void *c) { ARG_UNUSED(c); return k_uptime_get_32(); }
static void h_tx(void *c, uint8_t b) { ARG_UNUSED(c); uart_poll_out(link_dev, b); }
static int h_rx(void *c, uint8_t *b) { ARG_UNUSED(c); return k_msgq_get(&fila_rx, b, K_NO_WAIT) == 0; }
static uint32_t h_pend(void *c) { ARG_UNUSED(c); return k_msgq_num_used_get(&fila_rx); }
static uint32_t h_ult(void *c) { ARG_UNUSED(c); return (uint32_t)atomic_get(&ultimo_rx); }
static void h_desc(void *c) { ARG_UNUSED(c); k_msgq_purge(&fila_rx); }

static void h_led(void *c, enum cor cor)
{
	ARG_UNUSED(c);
	gpio_pin_set_dt(&led_r, cor & 1);
	gpio_pin_set_dt(&led_g, (cor >> 1) & 1);
	gpio_pin_set_dt(&led_b, (cor >> 2) & 1);
}

static void h_log(void *c, const char *msg)
{
	ARG_UNUSED(c);
	printk("[%7u] %s\n", k_uptime_get_32(), msg);
}

static uint32_t h_rand(void *c)
{
	static uint32_t s = 0x2545F491u;

	ARG_UNUSED(c);
	s ^= k_cycle_get_32(); /* cada placa tem um contador diferente */
	s ^= s << 13;
	s ^= s >> 17;
	s ^= s << 5;
	return s;
}

static const struct hal hal = {
	.ctx = NULL, .agora_ms = h_agora, .tx_byte = h_tx, .rx_byte = h_rx,
	.rx_pendentes = h_pend, .ultimo_rx_ms = h_ult, .descarta_rx = h_desc,
	.led = h_led, .log = h_log, .aleatorio = h_rand,
};

static struct maquina maq;

int main(void)
{
	if (!device_is_ready(link_dev) || !gpio_is_ready_dt(&led_r) || !gpio_is_ready_dt(&botao)) {
		printk("ERRO: UART do enlace, LED ou botao nao esta pronto\n");
		return 0;
	}
	gpio_pin_configure_dt(&led_r, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&led_g, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&led_b, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&botao, GPIO_INPUT);
	gpio_pin_interrupt_configure_dt(&botao, GPIO_INT_EDGE_TO_ACTIVE);
	gpio_init_callback(&botao_cb, botao_isr, BIT(botao.pin));
	gpio_add_callback(botao.port, &botao_cb);

	uart_irq_callback_user_data_set(link_dev, link_isr, NULL);
	uart_irq_rx_enable(link_dev);

	printk("\n=== Aula 12: sincronismo, colisao e integridade | modo %d ===\n",
	       CONFIG_APP_MODO);

	/* o LED pisca branco N vezes = modo gravado (evita confundir os testes) */
	for (int i = 0; i < CONFIG_APP_MODO; i++) {
		h_led(NULL, COR_BRANCO);
		k_msleep(300);
		h_led(NULL, COR_APAGADO);
		k_msleep(300);
	}
	k_msgq_purge(&fila_rx);

	maq_init(&maq, &hal, CONFIG_APP_MODO, IS_ENABLED(CONFIG_APP_INJETAR_ERROS),
		 CONFIG_APP_JANELA_MS);

	uint32_t t_resumo = k_uptime_get_32();

	for (;;) {
		if (atomic_cas(&botao_pedido, 1, 0)) {
			maq_botao(&maq);
		}
		maq_passo(&maq);

		if (k_uptime_get_32() - t_resumo >= 10000) {
			t_resumo += 10000;
			printk("[%7u] RESUMO estado=%s tx=%u rx_ok=%u erro_crc=%u erro_tam=%u "
			       "colisoes=%u ocupado=%u sync=%u\n",
			       k_uptime_get_32(), maq_estado_nome(maq.est), maq.c.tx_ok,
			       maq.c.rx_ok, maq.c.rx_erro_crc, maq.c.rx_erro_tam + maq.c.rx_erro_fim,
			       maq.c.colisoes, maq.c.canal_ocupado, maq.c.sincronismos);
		}
		k_msleep(1);
	}
	return 0;
}
