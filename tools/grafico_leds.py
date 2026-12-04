#!/usr/bin/env python3
"""Desenha a linha do tempo do LED RGB das placas A e B a partir dos CSV da
simulacao (03-sincronismo-colisao-integridade/results/sim_*_leds.csv).

Uso:  python tools/grafico_leds.py 03-sincronismo-colisao-integridade/results
"""
import csv
import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Patch

CORES = {0: ("apagado", "#d9d9d9"), 1: ("vermelho (colisao)", "#e53935"),
         2: ("verde (RX)", "#43a047"), 3: ("amarelo (canal ocupado)", "#fdd835"),
         4: ("azul (TX / ocioso)", "#1e88e5"), 5: ("magenta (msg corrompida)", "#d81b60"),
         6: ("ciano", "#00acc1"), 7: ("branco (msg recebida ok)", "#ffffff")}
TITULOS = {
    "sim_t1_sincronismo_modo1": "T1 - sincronismo por botao (modo 1)",
    "sim_t2_colisao_modo2": "T2 - colisao: botao de B no TX de A (modo 2)",
    "sim_t2_colisao_modo1": "T2 - comparacao: mesmo cenario no modo 1 (sem deteccao)",
    "sim_t3_integridade_modo3": "T3 - integridade: A injeta erros (modo 3)",
    "sim_t4_regressao_modo2": "T4 - regressao: T1 no modo 2",
    "sim_t4_regressao_modo3": "T4 - regressao: T1 + T2 no modo 3",
}


def desenha(arq: Path):
    eventos = {"A": [], "B": []}
    with arq.open() as f:
        for linha in csv.DictReader(f):
            eventos[linha["placa"]].append((int(linha["t_ms"]), int(linha["cor"])))
    fim = 41000 if "t2" in arq.stem or "modo3" in arq.stem and "t4" in arq.stem else 31000
    nome = arq.stem.replace("_leds", "")
    fig, ax = plt.subplots(figsize=(16, 2.8))
    for y, placa in ((1, "A"), (0, "B")):
        ev = eventos[placa] + [(fim, 0)]
        for (t0, c), (t1, _) in zip(ev, ev[1:]):
            if t1 > t0:
                ax.broken_barh([(t0 / 1000, (t1 - t0) / 1000)], (y - 0.35, 0.7),
                               facecolors=CORES[c][1],
                               edgecolors="black" if c == 7 else "none", linewidth=0.6)
    ax.axvline(1.0, color="black", ls="--", lw=1)
    ax.text(1.05, 1.45, "botao A", fontsize=9)
    if "t2" in nome or "t4_regressao_modo3" in nome:
        ax.axvline(13.0, color="black", ls="--", lw=1)
        ax.text(13.05, 1.45, "botao B", fontsize=9)
    ax.set_yticks([0, 1], ["Placa B", "Placa A"])
    ax.set_ylim(-0.6, 1.7)
    ax.set_xlim(0, fim / 1000)
    ax.set_xlabel("tempo (s)")
    ax.set_title(TITULOS.get(nome, nome), fontsize=11)
    usados = sorted({c for e in eventos.values() for _, c in e})
    ax.legend(handles=[Patch(facecolor=CORES[c][1], edgecolor="black", label=CORES[c][0])
                       for c in usados], loc="upper center", bbox_to_anchor=(0.5, -0.32),
              ncol=len(usados), fontsize=9, frameon=False)
    fig.tight_layout()
    saida = arq.with_name(nome + "_leds.png")
    fig.savefig(saida, dpi=110)
    plt.close(fig)
    print("gerado", saida)


if __name__ == "__main__":
    pasta = Path(sys.argv[1] if len(sys.argv) > 1 else ".")
    for arq in sorted(pasta.glob("sim_*_leds.csv")):
        desenha(arq)
