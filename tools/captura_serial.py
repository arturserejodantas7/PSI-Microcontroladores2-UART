#!/usr/bin/env python3
"""Salva o log serial de uma placa (evidencia da Aula 12).

Uso:  python tools/captura_serial.py COM5 03-sincronismo-colisao-integridade/results/t1_placaA.txt 60
      (porta, arquivo de saida, duracao em segundos; Ctrl+C encerra antes)
"""
import sys
import time

import serial

if len(sys.argv) < 3:
    sys.exit(__doc__)
porta, arquivo = sys.argv[1], sys.argv[2]
duracao = float(sys.argv[3]) if len(sys.argv) > 3 else 60
fim = time.time() + duracao
with serial.Serial(porta, 115200, timeout=0.2) as s, open(arquivo, "w", encoding="utf-8") as f:
    try:
        while time.time() < fim:
            linha = s.readline().decode(errors="replace")
            if linha:
                f.write(linha)
                f.flush()
                print(linha, end="")
    except KeyboardInterrupt:
        pass
print(f"\nSalvo em {arquivo}")
