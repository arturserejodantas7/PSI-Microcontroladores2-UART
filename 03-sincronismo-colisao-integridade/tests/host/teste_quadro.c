/* Testes unitarios do formato de mensagem (rodam no PC: make -C tests/host) */
#include <stdio.h>
#include <string.h>

#include "../../src/quadro.h"

static int falhas;
#define CHECA(c)                                                                 \
	do {                                                                     \
		if (!(c)) {                                                      \
			printf("  FALHOU linha %d: %s\n", __LINE__, #c);         \
			falhas++;                                                \
		}                                                                \
	} while (0)

static enum quadro_ev alimenta_tudo(struct rx_dec *d, const uint8_t *p, size_t n)
{
	enum quadro_ev ev = EV_NADA;

	for (size_t i = 0; i < n; i++) {
		enum quadro_ev e = quadro_alimenta(d, p[i]);

		if (e != EV_NADA) {
			ev = e;
		}
	}
	return ev;
}

int main(void)
{
	struct rx_dec d;
	uint8_t q[QUADRO_MAX_TOTAL];
	size_t n;

	printf("U1 CRC-8 do vetor padrao \"123456789\" = 0xF4\n");
	CHECA(crc8(0, (const uint8_t *)"123456789", 9) == 0xF4);

	printf("U2 quadro integro e aceito\n");
	n = quadro_monta((const uint8_t *)"msg 1", 5, q);
	CHECA(n == 9 && q[0] == QUADRO_STX && q[1] == 5 && q[8] == QUADRO_ETX);
	quadro_reinicia(&d, true);
	CHECA(alimenta_tudo(&d, q, n) == EV_MSG_OK && strcmp(d.dados, "msg 1") == 0);

	printf("U3 1 bit trocado no conteudo -> erro de CRC\n");
	q[3] ^= 0x01;
	quadro_reinicia(&d, true);
	CHECA(alimenta_tudo(&d, q, n) == EV_ERRO_CRC);

	printf("U4 mensagem cortada + silencio -> erro de tamanho\n");
	n = quadro_monta((const uint8_t *)"msg 2", 5, q);
	quadro_reinicia(&d, true);
	CHECA(alimenta_tudo(&d, q, 4) == EV_NADA && quadro_em_andamento(&d));
	CHECA(quadro_timeout(&d) == EV_ERRO_TAM && !quadro_em_andamento(&d));

	printf("U5 ETX errado -> erro de fim; TAM invalido -> erro de tamanho\n");
	q[n - 1] = 0x00;
	quadro_reinicia(&d, true);
	CHECA(alimenta_tudo(&d, q, n) == EV_ERRO_FIM);
	uint8_t tam0[] = {QUADRO_STX, 0};

	CHECA(alimenta_tudo(&d, tam0, 2) == EV_ERRO_TAM);

	printf("U6 SYNC fora do quadro e detectado; 0x16 dentro do quadro e dado\n");
	quadro_reinicia(&d, true);
	CHECA(quadro_alimenta(&d, QUADRO_SYNC) == EV_SYNC);
	uint8_t dado16[] = {0x16, 'a'};

	n = quadro_monta(dado16, 2, q);
	CHECA(alimenta_tudo(&d, q, n) == EV_MSG_OK && d.dados[0] == 0x16);

	printf("U7 lixo antes do STX e ignorado (ressincroniza no proximo quadro)\n");
	uint8_t lixo[] = {'x', 0xff, 'y'};

	quadro_reinicia(&d, true);
	CHECA(alimenta_tudo(&d, lixo, 3) == EV_NADA && !quadro_em_andamento(&d));
	n = quadro_monta((const uint8_t *)"ok", 2, q);
	CHECA(alimenta_tudo(&d, q, n) == EV_MSG_OK);

	printf("U8 modo texto: linha, linha vazia, SYNC e timeout\n");
	quadro_reinicia(&d, false);
	CHECA(alimenta_tudo(&d, (const uint8_t *)"msg 3\n", 6) == EV_MSG_OK &&
	      strcmp(d.dados, "msg 3") == 0);
	CHECA(alimenta_tudo(&d, (const uint8_t *)"\r\n", 2) == EV_NADA);
	CHECA(quadro_alimenta(&d, QUADRO_SYNC) == EV_SYNC);
	CHECA(alimenta_tudo(&d, (const uint8_t *)"ms", 2) == EV_NADA);
	CHECA(quadro_timeout(&d) == EV_NADA && !quadro_em_andamento(&d));

	printf("%s (%d falha(s))\n", falhas ? "TESTES UNITARIOS: FALHA" : "TESTES UNITARIOS: OK",
	       falhas);
	return falhas != 0;
}
