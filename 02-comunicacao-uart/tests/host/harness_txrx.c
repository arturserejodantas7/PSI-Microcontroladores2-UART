/* Roda o main.c REAL do txrx_5s no PC por 30 s de tempo virtual.
 * O PC envia "Durante TX" em t=2 s (janela TX, CT4) e "Hello" 1 s depois do
 * inicio de cada janela RX (t=6, 16 e 26 s, CT2). */
#include <stdlib.h>

#include "sim.h"

void sim_tick(void)
{
	sim_agora++;
	if (sim_agora == 2000) {
		fprintf(sim_saida[0], ">>> [%u ms] PC envia \"Durante TX\" (janela TX: deve ser descartado)\n",
			sim_agora);
		sim_recebe("Durante TX", 10);
	}
	if (sim_agora == 6000 || sim_agora == 16000 || sim_agora == 26000) {
		fprintf(sim_saida[0], ">>> [%u ms] PC envia \"Hello\"\n", sim_agora);
		sim_recebe("Hello", 5);
	}
	if (sim_agora > 30000) {
		fclose(sim_saida[0]);
		exit(0);
	}
}

bool sim_alimenta(void) { return false; }

int main(int argc, char **argv)
{
	char arq[256];

	snprintf(arq, sizeof(arq), "%s/sim_txrx_log.txt", argc > 1 ? argv[1] : ".");
	sim_saida[0] = fopen(arq, "w");
	fprintf(sim_saida[0], "# Teste automatizado (tests/host): main.c do txrx_5s com UART e tempo emulados\n");
	return app_main();
}
