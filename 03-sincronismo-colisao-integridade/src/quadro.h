/*
 * quadro.h - formato das mensagens no enlace entre as placas (codigo puro,
 * sem Zephyr, testado no PC em tests/host).
 *
 *   SYNC         : 1 byte 0x16, enviado no inicio de cada janela de TX.
 *   modos 1 e 2  : texto terminado em '\n'          ex.: "msg 7\n"
 *   modo 3       : STX | TAM | DADOS[TAM] | CRC8 | ETX
 *                  CRC-8 (poli 0x07, inicial 0x00) sobre TAM + DADOS.
 *
 * No modo 3 o TAM detecta mensagem incompleta (faltou byte) e o CRC detecta
 * conteudo alterado (byte trocado com o mesmo tamanho).
 */
#ifndef QUADRO_H
#define QUADRO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define QUADRO_SYNC 0x16
#define QUADRO_STX  0x02
#define QUADRO_ETX  0x03
#define QUADRO_MAX_DADOS 32
#define QUADRO_MAX_TOTAL (QUADRO_MAX_DADOS + 4)

enum quadro_ev {
	EV_NADA,       /* nada completo ainda */
	EV_SYNC,       /* byte de sincronismo recebido */
	EV_MSG_OK,     /* mensagem completa (e integra, no modo 3) */
	EV_ERRO_CRC,   /* modo 3: conteudo alterado */
	EV_ERRO_TAM,   /* modo 3: mensagem incompleta ou TAM invalido */
	EV_ERRO_FIM,   /* modo 3: faltou o ETX */
};

struct rx_dec {
	bool enquadrado; /* true = modo 3 (STX..ETX), false = texto */
	uint8_t est;
	uint8_t tam;
	uint8_t pos;
	uint8_t crc;
	char dados[QUADRO_MAX_DADOS + 1];
};

uint8_t crc8(uint8_t crc, const uint8_t *p, size_t n);
size_t quadro_monta(const uint8_t *dados, uint8_t n, uint8_t *saida);
void quadro_reinicia(struct rx_dec *d, bool enquadrado);
enum quadro_ev quadro_alimenta(struct rx_dec *d, uint8_t b);
bool quadro_em_andamento(const struct rx_dec *d);
enum quadro_ev quadro_timeout(struct rx_dec *d);

#endif
