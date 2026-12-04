/*
 * maquina.h - maquina de estados do enlace entre as duas placas.
 *
 * Codigo puro: o hardware (UART, LED, relogio) entra pela struct hal.
 * Na placa, main.c liga a hal ao Zephyr; no PC, tests/host simula duas
 * placas ligadas por um "fio" virtual.
 *
 * Modos (CONFIG_APP_MODO):
 *   1 = sincronismo por botao
 *   2 = 1 + sincronismo periodico + deteccao de colisao (ouvir o canal)
 *   3 = 2 + verificacao de integridade (TAM + CRC-8)
 */
#ifndef MAQUINA_H
#define MAQUINA_H

#include <stdbool.h>
#include <stdint.h>

#include "quadro.h"

/* bit0 = vermelho, bit1 = verde, bit2 = azul */
enum cor {
	COR_APAGADO = 0, COR_VERMELHO = 1, COR_VERDE = 2, COR_AMARELO = 3,
	COR_AZUL = 4, COR_MAGENTA = 5, COR_CIANO = 6, COR_BRANCO = 7,
};

enum estado { EST_OCIOSO, EST_TX, EST_RX, EST_ESPERA };

/* tempos do protocolo (ms) */
#define INTERVALO_MSG_MS 1000 /* uma mensagem por segundo na janela TX */
#define ATRASO_1A_MSG_MS 200  /* primeira mensagem 200 ms depois do SYNC */
#define MSGS_POR_JANELA  5    /* em 200, 1200, 2200, 3200, 4200 ms */
#define GUARDA_MS        500  /* ultimos 500 ms da janela TX: guarda */
#define LBT_MS           20   /* canal ocupado se chegou byte ha < 20 ms */
#define TIMEOUT_BYTE_MS  50   /* silencio no meio da mensagem = truncada */
#define ESPERA_MIN_MS    200  /* espera aleatoria apos colisao: */
#define ESPERA_FAIXA_MS  1300 /*   200 a 1500 ms */
#define PULSO_OK_MS      120
#define PULSO_ERRO_MS    400

struct hal {
	void *ctx;
	uint32_t (*agora_ms)(void *ctx);
	void (*tx_byte)(void *ctx, uint8_t b);
	int (*rx_byte)(void *ctx, uint8_t *b);   /* 1 = havia byte */
	uint32_t (*rx_pendentes)(void *ctx);
	uint32_t (*ultimo_rx_ms)(void *ctx);     /* instante do ultimo byte */
	void (*descarta_rx)(void *ctx);
	void (*led)(void *ctx, enum cor c);
	void (*log)(void *ctx, const char *msg);
	uint32_t (*aleatorio)(void *ctx);
};

struct contadores {
	uint32_t tx_ok, rx_ok, rx_erro_crc, rx_erro_tam, rx_erro_fim;
	uint32_t colisoes, canal_ocupado, sincronismos, descartados;
};

struct maquina {
	const struct hal *hal;
	uint8_t modo;
	bool injetar;           /* modo 3: estraga mensagens de proposito */
	uint32_t janela_ms;
	enum estado est;
	uint32_t t_ini, t_prox_msg, t_espera_fim, t_ult_byte, t_pulso_fim;
	enum cor cor_pulso, cor_atual;
	bool espera_por_colisao;
	uint8_t msgs_janela;
	uint32_t seq;
	struct rx_dec dec;
	struct contadores c;
	char ultima_msg[QUADRO_MAX_DADOS + 1];
};

void maq_init(struct maquina *m, const struct hal *h, uint8_t modo, bool injetar,
	      uint32_t janela_ms);
void maq_botao(struct maquina *m);
void maq_passo(struct maquina *m); /* chamar a cada ~1 ms, nao bloqueia */
const char *maq_estado_nome(enum estado e);

#endif
