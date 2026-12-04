#!/usr/bin/env python3
"""Gera uma imagem estilo terminal de um log de texto (captura de tela).

Uso:  python tools/log_para_png.py entrada.txt saida.png ["titulo"]
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

entrada, saida = sys.argv[1], sys.argv[2]
titulo = sys.argv[3] if len(sys.argv) > 3 else entrada
linhas = open(entrada, encoding="utf-8").read().rstrip("\n").split("\n")
largura = max(len(l) for l in linhas)
fig = plt.figure(figsize=(max(7, largura * 0.085), 0.6 + 0.2 * len(linhas)))
fig.patch.set_facecolor("#1e1e1e")
fig.text(0.01, 0.995, titulo, color="#9cdcfe", family="monospace", fontsize=10,
         va="top", weight="bold")
for i, l in enumerate(linhas):
    cor = "#6a9955" if l.startswith("#") else "#ce9178" if l.startswith(">>>") else "#d4d4d4"
    fig.text(0.01, 1 - (0.45 + 0.2 * (i + 1)) / (0.6 + 0.2 * len(linhas)), l, color=cor,
             family="monospace", fontsize=9, va="top")
fig.savefig(saida, dpi=110, facecolor=fig.get_facecolor())
print("gerado", saida)
