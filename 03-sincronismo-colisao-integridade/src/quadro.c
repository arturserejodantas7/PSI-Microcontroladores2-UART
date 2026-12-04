#include "quadro.h"

#include <string.h>

enum { E_ESPERA, E_TAM, E_DADOS, E_CRC, E_FIM, E_LINHA = E_DADOS };

uint8_t crc8(uint8_t crc, const uint8_t *p, size_t n)
{
	while (n--) {
		crc ^= *p++;
		for (int i = 0; i < 8; i++) {
			crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
		}
	}
	return crc;
}

size_t quadro_monta(const uint8_t *dados, uint8_t n, uint8_t *saida)
{
	if (n == 0 || n > QUADRO_MAX_DADOS) {
		return 0;
	}
	saida[0] = QUADRO_STX;
	saida[1] = n;
	memcpy(&saida[2], dados, n);
	saida[2 + n] = crc8(0, &saida[1], (size_t)n + 1);
	saida[3 + n] = QUADRO_ETX;
	return (size_t)n + 4;
}

void quadro_reinicia(struct rx_dec *d, bool enquadrado)
{
	memset(d, 0, sizeof(*d));
	d->enquadrado = enquadrado;
	d->est = E_ESPERA;
}

static enum quadro_ev alimenta_texto(struct rx_dec *d, uint8_t b)
{
	if (b == QUADRO_SYNC) {
		d->pos = 0;
		d->est = E_ESPERA;
		return EV_SYNC;
	}
	if (b == '\r') {
		return EV_NADA;
	}
	if (b == '\n') {
		if (d->pos == 0) {
			return EV_NADA;
		}
		d->dados[d->pos] = '\0';
		d->pos = 0;
		d->est = E_ESPERA;
		return EV_MSG_OK;
	}
	if (d->pos < QUADRO_MAX_DADOS) {
		d->dados[d->pos++] = (char)b;
	}
	d->est = E_LINHA;
	return EV_NADA;
}

enum quadro_ev quadro_alimenta(struct rx_dec *d, uint8_t b)
{
	if (!d->enquadrado) {
		return alimenta_texto(d, b);
	}

	switch (d->est) {
	case E_ESPERA:
		/* fora de um quadro: SYNC ou inicio de quadro; o resto e lixo */
		if (b == QUADRO_SYNC) {
			return EV_SYNC;
		}
		if (b == QUADRO_STX) {
			d->est = E_TAM;
		}
		return EV_NADA;
	case E_TAM:
		if (b == 0 || b > QUADRO_MAX_DADOS) {
			d->est = E_ESPERA;
			return EV_ERRO_TAM;
		}
		d->tam = b;
		d->pos = 0;
		d->est = E_DADOS;
		return EV_NADA;
	case E_DADOS:
		/* dentro do quadro nenhum byte tem significado especial */
		d->dados[d->pos++] = (char)b;
		if (d->pos == d->tam) {
			d->est = E_CRC;
		}
		return EV_NADA;
	case E_CRC:
		d->crc = b;
		d->est = E_FIM;
		return EV_NADA;
	default: { /* E_FIM */
		d->est = E_ESPERA;
		if (b != QUADRO_ETX) {
			return EV_ERRO_FIM;
		}
		uint8_t calc = crc8(0, &d->tam, 1);

		calc = crc8(calc, (const uint8_t *)d->dados, d->tam);
		if (calc != d->crc) {
			return EV_ERRO_CRC;
		}
		d->dados[d->tam] = '\0';
		return EV_MSG_OK;
	}
	}
}

bool quadro_em_andamento(const struct rx_dec *d)
{
	return d->est != E_ESPERA;
}

enum quadro_ev quadro_timeout(struct rx_dec *d)
{
	bool estava = quadro_em_andamento(d);

	d->est = E_ESPERA;
	d->pos = 0;
	/* modo 3: quadro parou no meio = chegaram menos bytes que o TAM.
	 * modos 1/2: linha incompleta e so descartada (sem verificacao). */
	return (estava && d->enquadrado) ? EV_ERRO_TAM : EV_NADA;
}
