/* Roda o main.c REAL do echo_bot no PC e executa os casos CT1..CT4. */
#include <stdlib.h>
#include <string.h>

#include "sim.h"

static const char *dir;
static const struct {
	const char *nome, *desc, *envio;
} casos[] = {
	{"ct1", "Eco basico", "Hello World!\r"},
	{"ct2", "Linha vazia (so Enter)", "\r"},
	{"ct3", "Linha longa (50 caracteres, buffer de 32)",
	 "AAAAAAAAAAAAAAAAAAAAAAAAABBBBBBBBBBBBBBBBBBBBBBBBB\r"},
	{"ct4", "Duas linhas seguidas (fila de mensagens)", "primeira\rsegunda\r"},
	{"ct5", "Terminal que envia CR+LF no Enter", "um\r\ndois\r\n"},
};
static unsigned prox;

static FILE *abre(const char *nome)
{
	char arq[256];

	snprintf(arq, sizeof(arq), "%s/sim_%s.txt", dir, nome);
	FILE *f = fopen(arq, "w");

	fprintf(f, "# Teste automatizado (tests/host): main.c do echo_bot com UART emulada\n");
	return f;
}

void sim_tick(void) { sim_agora++; }

bool sim_alimenta(void) /* main esta em k_msgq_get(K_FOREVER): PC envia o proximo caso */
{
	if (sim_saida[0]) {
		fclose(sim_saida[0]);
	}
	if (prox == sizeof(casos) / sizeof(casos[0])) {
		fclose(sim_saida[1]);
		exit(0);
	}
	sim_saida[0] = abre(casos[prox].nome);
	fprintf(sim_saida[0], "# %s - %s\n> enviado: \"", casos[prox].nome, casos[prox].desc);
	for (const char *c = casos[prox].envio; *c; c++) {
		fputs(*c == '\r' ? "\\r" : *c == '\n' ? "\\n" : (char[]){*c, 0}, sim_saida[0]);
	}
	fprintf(sim_saida[0], "\"\n< recebido:\n");
	fprintf(sim_saida[1], "\n>>> PC envia (%s): %s\n", casos[prox].nome, casos[prox].desc);
	sim_recebe(casos[prox].envio, strlen(casos[prox].envio));
	prox++;
	return true;
}

int main(int argc, char **argv)
{
	dir = argc > 1 ? argv[1] : ".";
	sim_saida[0] = abre("ct0_boas_vindas");
	sim_saida[1] = abre("terminal_completo");
	return app_main();
}
