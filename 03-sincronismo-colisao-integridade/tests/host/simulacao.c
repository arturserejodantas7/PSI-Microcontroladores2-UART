/*
 * Simulacao no PC de DUAS placas rodando a mesma maquina de estados
 * (src/maquina.c), ligadas por um fio virtual TX->RX cruzado.
 * Passo de 1 ms. A placa B tem relogio 50 ppm mais rapido e outro instante
 * de boot, como duas placas reais.
 *
 * Nao substitui o teste na placa: serve para validar a logica antes (TDD).
 */
#include <stdio.h>
#include <string.h>

#include "../../src/maquina.h"

struct placa {
	char nome;
	uint32_t offset;
	uint8_t fila[1024];
	uint32_t ini, fim;
	uint32_t ultimo_rx;
	uint32_t ult_tx; /* ms do ultimo byte enviado */
	uint32_t rng;
	enum cor led;
	struct placa *par;
	FILE *flog; /* log no formato da placa (evidencias) */
	struct maquina m;
	struct hal hal;
};

static uint32_t T;          /* tempo "real" da simulacao (ms) */
static int verbose;

static uint32_t agora(void *c)
{
	struct placa *p = c;

	return T + p->offset + (p->nome == 'B' ? T / 20000 : 0);
}
static void tx(void *c, uint8_t b)
{
	struct placa *d = ((struct placa *)c)->par;

	((struct placa *)c)->ult_tx = T;
	d->fila[d->fim++ % sizeof(d->fila)] = b;
	d->ultimo_rx = agora(d);
}
static int rx(void *c, uint8_t *b)
{
	struct placa *p = c;

	if (p->ini == p->fim) {
		return 0;
	}
	*b = p->fila[p->ini++ % sizeof(p->fila)];
	return 1;
}
static uint32_t pend(void *c) { return ((struct placa *)c)->fim - ((struct placa *)c)->ini; }
static uint32_t ult(void *c) { return ((struct placa *)c)->ultimo_rx; }
static void desc(void *c) { ((struct placa *)c)->ini = ((struct placa *)c)->fim; }
static FILE *fcsv; /* linha do tempo do LED (evidencias) */
static void led(void *c, enum cor k)
{
	struct placa *p = c;

	p->led = k;
	if (fcsv) {
		fprintf(fcsv, "%u,%c,%d\n", (unsigned)T, p->nome, (int)k);
	}
}
static void lg(void *c, const char *s)
{
	struct placa *p = c;

	if (p->flog) {
		fprintf(p->flog, "[%7u] %s\n", (unsigned)agora(p), s);
	}
	if (verbose) {
		printf("  [%6u] %c: %s\n", (unsigned)T, p->nome, s);
	}
}
static uint32_t rnd(void *c)
{
	struct placa *p = c;

	p->rng ^= p->rng << 13;
	p->rng ^= p->rng >> 17;
	p->rng ^= p->rng << 5;
	return p->rng;
}

static struct placa A, B;

static void monta(uint8_t modo, bool inj_a)
{
	struct placa *v[2] = {&A, &B};

	memset(&A, 0, sizeof(A));
	memset(&B, 0, sizeof(B));
	A.nome = 'A';
	B.nome = 'B';
	B.offset = 37; /* B ligou 37 ms antes */
	A.rng = 0x1234567;
	B.rng = 0x89abcde;
	A.par = &B;
	B.par = &A;
	T = 0;
	A.ult_tx = B.ult_tx = 0xffffffffu;
	for (int i = 0; i < 2; i++) {
		struct placa *p = v[i];

		p->hal = (struct hal){p, agora, tx, rx, pend, ult, desc, led, lg, rnd};
		maq_init(&p->m, &p->hal, modo, i == 0 && inj_a, 5000);
	}
}

/* roda ate t_fim; devolve quantos ms as duas placas colocaram bytes no fio
 * ao mesmo tempo (colisao real no fio) */
static uint32_t roda(uint32_t t_fim, uint32_t botao_a, uint32_t botao_b)
{
	uint32_t ambos_tx = 0;

	for (; T < t_fim; T++) {
		if (T == botao_a) {
			maq_botao(&A.m);
		}
		if (T == botao_b) {
			maq_botao(&B.m);
		}
		maq_passo(&A.m);
		maq_passo(&B.m);
		ambos_tx += (A.ult_tx == T && B.ult_tx == T);
	}
	return ambos_tx;
}

static int falhas;
#define CHECA(c)                                                                 \
	do {                                                                     \
		printf("    %-62s %s\n", #c, (c) ? "ok" : "FALHOU");             \
		falhas += !(c);                                                  \
	} while (0)

#define NUNCA 0xffffffffu

/* ---------- geracao das evidencias da simulacao (./simulacao evid <pasta>) ---------- */

static void resumo(struct placa *p)
{
	struct contadores *c = &p->m.c;

	fprintf(p->flog,
		"[%7u] RESUMO estado=%s tx=%u rx_ok=%u erro_crc=%u erro_tam=%u colisoes=%u "
		"ocupado=%u sync=%u\n",
		(unsigned)agora(p), maq_estado_nome(p->m.est), c->tx_ok, c->rx_ok, c->rx_erro_crc,
		c->rx_erro_tam + c->rx_erro_fim, c->colisoes, c->canal_ocupado, c->sincronismos);
}

static void cenario(const char *dir, const char *nome, const char *titulo, uint8_t modo,
		    bool inj_a, uint32_t botao_b, uint32_t fim)
{
	char arq[256];
	FILE *fa, *fb;

	monta(modo, inj_a);
	snprintf(arq, sizeof(arq), "%s/%s_placaA.txt", dir, nome);
	fa = fopen(arq, "w");
	snprintf(arq, sizeof(arq), "%s/%s_placaB.txt", dir, nome);
	fb = fopen(arq, "w");
	snprintf(arq, sizeof(arq), "%s/%s_leds.csv", dir, nome);
	fcsv = fopen(arq, "w");
	fprintf(fcsv, "t_ms,placa,cor\n");
	A.flog = fa;
	B.flog = fb;
	for (int i = 0; i < 2; i++) {
		FILE *f = i ? fb : fa;

		fprintf(f, "# Teste automatizado (tests/host/simulacao.c): placas A e B emuladas\n");
		fprintf(f, "# %s | placa %c | modo %u%s\n", titulo, i ? 'B' : 'A', modo,
			(!i && inj_a) ? " com injecao de erros" : "");
		fprintf(f, "# botao A em t=1000 ms%s\n",
			botao_b != NUNCA ? ", botao B em t=13000 ms" : "");
		fprintf(f, "\n=== Aula 12: sincronismo, colisao e integridade | modo %u ===\n", modo);
	}
	/* repete o modo de inicializacao (maq_init ja logou antes do flog existir) */
	fprintf(fa, "[%7u] modo %u%s - aguardando botao ou SYNC\n", 0u, modo,
		inj_a ? " (com injecao de erros)" : "");
	fprintf(fb, "[%7u] modo %u - aguardando botao ou SYNC\n", (unsigned)agora(&B), modo);
	fprintf(fcsv, "0,A,%d\n0,B,%d\n", (int)A.led, (int)B.led);

	for (; T < fim; T++) {
		if (T == 1000) {
			fprintf(fa, "[%7u] (botao da placa A pressionado)\n", (unsigned)agora(&A));
			maq_botao(&A.m);
		}
		if (T == botao_b) {
			fprintf(fb, "[%7u] (botao da placa B pressionado)\n", (unsigned)agora(&B));
			maq_botao(&B.m);
		}
		maq_passo(&A.m);
		maq_passo(&B.m);
		if (T > 0 && T % 10000 == 0) {
			resumo(&A);
			resumo(&B);
		}
	}
	fclose(fa);
	fclose(fb);
	fclose(fcsv);
	fcsv = NULL;
	A.flog = B.flog = NULL;
	printf("%-26s A: tx=%u rx_ok=%u erros=%u colisoes=%u | B: tx=%u rx_ok=%u erros=%u colisoes=%u\n",
	       nome, A.m.c.tx_ok, A.m.c.rx_ok, A.m.c.rx_erro_crc + A.m.c.rx_erro_tam,
	       A.m.c.colisoes, B.m.c.tx_ok, B.m.c.rx_ok, B.m.c.rx_erro_crc + B.m.c.rx_erro_tam,
	       B.m.c.colisoes);
}

static int evidencias(const char *dir)
{
	cenario(dir, "sim_t1_sincronismo_modo1", "T1 sincronismo por botao", 1, false, NUNCA, 31000);
	cenario(dir, "sim_t2_colisao_modo2", "T2 colisao (botao B no TX de A)", 2, false, 13000, 41000);
	cenario(dir, "sim_t2_colisao_modo1", "T2 comparacao no modo 1", 1, false, 13000, 41000);
	cenario(dir, "sim_t3_integridade_modo3", "T3 integridade (A injeta erros)", 3, true, NUNCA, 31000);
	cenario(dir, "sim_t4_regressao_modo2", "T4 regressao: T1 no modo 2", 2, false, NUNCA, 31000);
	cenario(dir, "sim_t4_regressao_modo3", "T4 regressao: T1+T2 no modo 3", 3, false, 13000, 41000);
	return 0;
}

int main(int argc, char **argv)
{
	if (argc > 2 && strcmp(argv[1], "evid") == 0) {
		return evidencias(argv[2]);
	}
	verbose = argc > 1;
	uint32_t sobrep;

	printf("S1 modo 1: botao em A sincroniza (A transmite, B recebe)\n");
	monta(1, false);
	roda(3000, 1000, NUNCA);
	CHECA(A.m.est == EST_TX && B.m.est == EST_RX);
	CHECA(A.led == COR_AZUL && B.led != COR_AZUL);
	roda(8000, NUNCA, NUNCA);
	CHECA(A.m.est == EST_RX && B.m.est == EST_TX);
	sobrep = roda(41000, NUNCA, NUNCA);
	printf("    A enviou %u, B recebeu %u | B enviou %u, A recebeu %u\n", A.m.c.tx_ok,
	       B.m.c.rx_ok, B.m.c.tx_ok, A.m.c.rx_ok);
	CHECA(sobrep == 0);
	CHECA(B.m.c.rx_ok == A.m.c.tx_ok && A.m.c.rx_ok == B.m.c.tx_ok && A.m.c.tx_ok >= 15);

	printf("S2 modo 1: botao de B apertado no meio do TX de A (falha esperada)\n");
	monta(1, false);
	roda(13000, 1000, NUNCA);
	sobrep = roda(60000, NUNCA, 13000);
	printf("    ms com bytes das duas no fio: %u | colisoes detectadas: %u | perdidas: %u\n",
	       sobrep, A.m.c.colisoes + B.m.c.colisoes,
	       (A.m.c.tx_ok - B.m.c.rx_ok) + (B.m.c.tx_ok - A.m.c.rx_ok));
	CHECA(A.m.c.colisoes + B.m.c.colisoes == 0);
	CHECA((A.m.c.tx_ok - B.m.c.rx_ok) + (B.m.c.tx_ok - A.m.c.rx_ok) >= 10);

	printf("S3 modo 2: mesmo cenario -> colisao detectada e sincronismo recuperado\n");
	monta(2, false);
	roda(13000, 1000, NUNCA);
	roda(30000, NUNCA, 13000);
	printf("    colisoes detectadas: A=%u B=%u | canal ocupado: A=%u B=%u\n", A.m.c.colisoes,
	       B.m.c.colisoes, A.m.c.canal_ocupado, B.m.c.canal_ocupado);
	CHECA(A.m.c.colisoes + B.m.c.colisoes >= 1);
	uint32_t a_tx = A.m.c.tx_ok, b_rx = B.m.c.rx_ok, b_tx = B.m.c.tx_ok, a_rx = A.m.c.rx_ok;

	sobrep = roda(60000, NUNCA, NUNCA);
	printf("    de 30 s a 60 s: A->B %u/%u, B->A %u/%u, ms com bytes das duas: %u\n",
	       B.m.c.rx_ok - b_rx, A.m.c.tx_ok - a_tx, A.m.c.rx_ok - a_rx, B.m.c.tx_ok - b_tx,
	       sobrep);
	CHECA(sobrep == 0 && B.m.c.rx_ok - b_rx == A.m.c.tx_ok - a_tx && A.m.c.tx_ok - a_tx >= 10);
	CHECA(A.m.c.rx_ok - a_rx == B.m.c.tx_ok - b_tx && B.m.c.tx_ok - b_tx >= 10);

	printf("S4 modo 2: botoes das duas placas no mesmo instante\n");
	monta(2, false);
	roda(20000, 1000, 1000); /* mesmo instante */
	printf("    colisoes: A=%u B=%u | canal ocupado: A=%u B=%u | estados: A=%s B=%s\n",
	       A.m.c.colisoes, B.m.c.colisoes, A.m.c.canal_ocupado, B.m.c.canal_ocupado,
	       maq_estado_nome(A.m.est), maq_estado_nome(B.m.est));
	CHECA(A.m.c.colisoes + B.m.c.colisoes + A.m.c.canal_ocupado + B.m.c.canal_ocupado >= 1);
	a_tx = A.m.c.tx_ok, b_rx = B.m.c.rx_ok;
	sobrep = roda(50000, NUNCA, NUNCA);
	CHECA(sobrep == 0 && B.m.c.rx_ok - b_rx == A.m.c.tx_ok - a_tx && A.m.c.tx_ok - a_tx >= 10);

	printf("S5 modo 3: A injeta erros (1 a cada 3 com CRC errado, 1 a cada 3 truncada)\n");
	monta(3, true);
	roda(41000, 1000, NUNCA);
	printf("    B recebeu: ok=%u erro_crc=%u erro_tam=%u erro_fim=%u (A enviou %u)\n",
	       B.m.c.rx_ok, B.m.c.rx_erro_crc, B.m.c.rx_erro_tam, B.m.c.rx_erro_fim, A.m.c.tx_ok);
	printf("    A recebeu: ok=%u erros=%u (B enviou %u, sem injecao)\n", A.m.c.rx_ok,
	       A.m.c.rx_erro_crc + A.m.c.rx_erro_tam + A.m.c.rx_erro_fim, B.m.c.tx_ok);
	CHECA(B.m.c.rx_ok + B.m.c.rx_erro_crc + B.m.c.rx_erro_tam == A.m.c.tx_ok);
	CHECA(B.m.c.rx_erro_crc >= 6 && B.m.c.rx_erro_tam >= 6 && B.m.c.rx_ok >= 6);
	CHECA(A.m.c.rx_ok == B.m.c.tx_ok && A.m.c.rx_erro_crc + A.m.c.rx_erro_tam == 0);

	printf("S6 regressao modo 3: sincronismo e colisao continuam funcionando\n");
	monta(3, false);
	roda(13000, 1000, NUNCA);
	CHECA(A.m.c.tx_ok > 0 && B.m.c.rx_ok == A.m.c.tx_ok);
	roda(30000, NUNCA, 13000);
	CHECA(A.m.c.colisoes + B.m.c.colisoes >= 1);
	a_tx = A.m.c.tx_ok, b_rx = B.m.c.rx_ok;
	sobrep = roda(60000, NUNCA, NUNCA);
	CHECA(sobrep == 0 && B.m.c.rx_ok - b_rx == A.m.c.tx_ok - a_tx && A.m.c.tx_ok - a_tx >= 10);

	printf("%s (%d falha(s))\n", falhas ? "SIMULACAO: FALHA" : "SIMULACAO: OK", falhas);
	return falhas != 0;
}
