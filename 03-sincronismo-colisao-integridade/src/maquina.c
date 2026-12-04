#include "maquina.h"

#include <string.h>

#ifdef __ZEPHYR__
#include <zephyr/sys/printk.h>
#define FMT snprintk
#else
#include <stdio.h>
#define FMT snprintf
#endif

#define H(m) ((m)->hal)
#define PASSOU(agora, t) ((int32_t)((agora) - (t)) >= 0)

static void logf_(struct maquina *m, const char *txt)
{
	if (H(m)->log) {
		H(m)->log(H(m)->ctx, txt);
	}
}

#define LOG(m, ...)                                                              \
	do {                                                                     \
		char b_[96];                                                     \
		FMT(b_, sizeof(b_), __VA_ARGS__);                                \
		logf_(m, b_);                                                    \
	} while (0)

const char *maq_estado_nome(enum estado e)
{
	static const char *const n[] = {"OCIOSO", "TX", "RX", "ESPERA"};

	return n[e];
}

static void pulso(struct maquina *m, uint32_t agora, enum cor c, uint32_t dur)
{
	m->cor_pulso = c;
	m->t_pulso_fim = agora + dur;
}

static void entra_rx(struct maquina *m, uint32_t agora, const char *motivo)
{
	m->est = EST_RX;
	m->t_ini = agora;
	m->t_ult_byte = agora;
	quadro_reinicia(&m->dec, m->modo >= 3);
	LOG(m, "-> RX (%s)", motivo);
}

static void entra_espera(struct maquina *m, uint32_t agora, bool colisao, const char *motivo)
{
	uint32_t dur = ESPERA_MIN_MS + H(m)->aleatorio(H(m)->ctx) % ESPERA_FAIXA_MS;

	m->est = EST_ESPERA;
	m->espera_por_colisao = colisao;
	m->t_espera_fim = agora + dur;
	LOG(m, "-> ESPERA %u ms (%s)", (unsigned)dur, motivo);
}

static void colisao(struct maquina *m, uint32_t agora, const char *motivo)
{
	m->c.colisoes++;
	H(m)->descarta_rx(H(m)->ctx);
	LOG(m, "COLISAO: %s", motivo);
	entra_espera(m, agora, true, "colisao");
}

static bool canal_ocupado(struct maquina *m, uint32_t agora)
{
	return H(m)->rx_pendentes(H(m)->ctx) > 0 ||
	       (agora - H(m)->ultimo_rx_ms(H(m)->ctx)) < LBT_MS;
}

/* Envia byte a byte. Nos modos 2 e 3 ouve o canal apos cada byte: se chegou
 * algo enquanto transmitimos, a outra placa tambem esta transmitindo. */
static bool envia(struct maquina *m, const uint8_t *p, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		H(m)->tx_byte(H(m)->ctx, p[i]);
		if (m->modo >= 2 && H(m)->rx_pendentes(H(m)->ctx) > 0) {
			return false;
		}
	}
	return true;
}

static void inicia_tx(struct maquina *m, uint32_t agora, bool com_sync, const char *motivo)
{
	if (m->modo >= 2 && canal_ocupado(m, agora)) {
		m->c.canal_ocupado++;
		entra_espera(m, agora, false, "canal ocupado, nao transmite");
		return;
	}
	m->est = EST_TX;
	m->t_ini = agora;
	m->t_prox_msg = agora + ATRASO_1A_MSG_MS;
	m->msgs_janela = 0;
	LOG(m, "-> TX (%s)%s", motivo, com_sync ? " + SYNC" : "");
	if (com_sync) {
		uint8_t s = QUADRO_SYNC;

		if (!envia(m, &s, 1)) {
			colisao(m, agora, "durante o SYNC");
		}
	}
}

static void envia_mensagem(struct maquina *m, uint32_t agora)
{
	char txt[16];
	uint8_t buf[QUADRO_MAX_TOTAL];
	size_t len;
	const char *tipo = "";
	int n = FMT(txt, sizeof(txt), "msg %u", (unsigned)m->seq);

	if (m->modo >= 3) {
		len = quadro_monta((const uint8_t *)txt, (uint8_t)n, buf);
		if (m->injetar && m->seq % 3 == 1) {
			buf[2] ^= 0x01; /* troca 1 bit depois do CRC calculado */
			tipo = " [erro injetado: conteudo]";
		} else if (m->injetar && m->seq % 3 == 2) {
			len = 2 + (size_t)n - 3; /* corta os 3 ultimos bytes + CRC + ETX */
			tipo = " [erro injetado: truncada]";
		}
	} else {
		memcpy(buf, txt, (size_t)n);
		buf[n] = '\n';
		len = (size_t)n + 1;
	}
	m->seq++;
	m->msgs_janela++;
	m->t_prox_msg += INTERVALO_MSG_MS;

	if (!envia(m, buf, len)) {
		colisao(m, agora, "durante o envio de mensagem");
		return;
	}
	m->c.tx_ok++;
	LOG(m, "TX '%s'%s", txt, tipo);
}

static void trata_evento(struct maquina *m, uint32_t agora, enum quadro_ev ev)
{
	switch (ev) {
	case EV_NADA:
		break;
	case EV_SYNC:
		m->c.sincronismos++;
		entra_rx(m, agora, "SYNC recebido, janela realinhada");
		break;
	case EV_MSG_OK:
		m->c.rx_ok++;
		memcpy(m->ultima_msg, m->dec.dados, sizeof(m->ultima_msg));
		LOG(m, "RX ok '%s'", m->dec.dados);
		pulso(m, agora, COR_BRANCO, PULSO_OK_MS);
		break;
	case EV_ERRO_CRC:
		m->c.rx_erro_crc++;
		LOG(m, "RX ERRO de integridade: CRC nao confere");
		pulso(m, agora, COR_MAGENTA, PULSO_ERRO_MS);
		break;
	case EV_ERRO_TAM:
		m->c.rx_erro_tam++;
		LOG(m, "RX ERRO de integridade: mensagem incompleta (TAM)");
		pulso(m, agora, COR_MAGENTA, PULSO_ERRO_MS);
		break;
	case EV_ERRO_FIM:
		m->c.rx_erro_fim++;
		LOG(m, "RX ERRO de integridade: faltou ETX");
		pulso(m, agora, COR_MAGENTA, PULSO_ERRO_MS);
		break;
	}
}

static void atualiza_led(struct maquina *m, uint32_t agora)
{
	enum cor c;

	if (!PASSOU(agora, m->t_pulso_fim)) {
		c = m->cor_pulso;
	} else {
		switch (m->est) {
		case EST_OCIOSO:
			c = ((agora / 250) % 4 == 0) ? COR_AZUL : COR_APAGADO;
			break;
		case EST_TX:
			c = COR_AZUL;
			break;
		case EST_RX:
			c = COR_VERDE;
			break;
		default:
			c = m->espera_por_colisao ? COR_VERMELHO : COR_AMARELO;
			break;
		}
	}
	if (c != m->cor_atual) {
		m->cor_atual = c;
		H(m)->led(H(m)->ctx, c);
	}
}

void maq_init(struct maquina *m, const struct hal *h, uint8_t modo, bool injetar,
	      uint32_t janela_ms)
{
	memset(m, 0, sizeof(*m));
	m->hal = h;
	m->modo = modo;
	m->injetar = injetar && modo >= 3;
	m->janela_ms = janela_ms;
	m->est = EST_OCIOSO;
	m->cor_atual = (enum cor)0xff; /* forca a primeira escrita no LED */
	m->t_pulso_fim = h->agora_ms(h->ctx);
	quadro_reinicia(&m->dec, modo >= 3);
	LOG(m, "modo %u%s - aguardando botao ou SYNC", modo,
	    m->injetar ? " (com injecao de erros)" : "");
}

void maq_botao(struct maquina *m)
{
	uint32_t agora = H(m)->agora_ms(H(m)->ctx);

	if (m->est == EST_TX) {
		LOG(m, "botao ignorado: ja esta em TX");
		return;
	}
	inicia_tx(m, agora, true, "botao");
}

void maq_passo(struct maquina *m)
{
	const struct hal *h = H(m);
	uint32_t agora = h->agora_ms(h->ctx);
	uint8_t b;

	switch (m->est) {
	case EST_OCIOSO:
		while (m->est == EST_OCIOSO && h->rx_byte(h->ctx, &b)) {
			if (quadro_alimenta(&m->dec, b) == EV_SYNC) {
				m->c.sincronismos++;
				entra_rx(m, agora, "SYNC recebido");
			}
		}
		break;

	case EST_TX:
		if (h->rx_pendentes(h->ctx) > 0) {
			if (m->modo >= 2) {
				if (agora - m->t_ini < m->janela_ms - GUARDA_MS) {
					colisao(m, agora, "recebeu dados na janela TX");
				} else {
					/* guarda: o parceiro comecou a janela dele */
					entra_rx(m, agora, "parceiro iniciou TX");
				}
				break;
			}
			h->descarta_rx(h->ctx); /* modo 1: nao percebe nada */
			m->c.descartados++;
		}
		if (m->msgs_janela < MSGS_POR_JANELA && PASSOU(agora, m->t_prox_msg)) {
			envia_mensagem(m, agora);
			if (m->est != EST_TX) {
				break;
			}
		}
		if (agora - m->t_ini >= m->janela_ms) {
			entra_rx(m, agora, "fim da janela TX");
		}
		break;

	case EST_RX:
		while (m->est == EST_RX && h->rx_byte(h->ctx, &b)) {
			m->t_ult_byte = agora;
			trata_evento(m, agora, quadro_alimenta(&m->dec, b));
		}
		if (quadro_em_andamento(&m->dec) && agora - m->t_ult_byte > TIMEOUT_BYTE_MS) {
			trata_evento(m, agora, quadro_timeout(&m->dec));
		}
		if (agora - m->t_ini >= m->janela_ms) {
			/* modo 1: SYNC so no botao; modos 2 e 3: SYNC em toda janela */
			inicia_tx(m, agora, m->modo >= 2, "fim da janela RX");
		}
		break;

	case EST_ESPERA:
		if (h->rx_pendentes(h->ctx) > 0) {
			entra_rx(m, agora, "parceiro ocupou o canal");
		} else if (PASSOU(agora, m->t_espera_fim)) {
			inicia_tx(m, agora, true, "fim da espera");
		}
		break;
	}
	atualiza_led(m, agora);
}
