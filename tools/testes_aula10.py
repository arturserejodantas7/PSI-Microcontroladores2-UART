#!/usr/bin/env python3
"""Roda os casos de teste da Aula 10 na placa e salva as evidencias.

Uso (na raiz do repositorio, placa ligada no USB):
    pip install pyserial
    python tools/testes_aula10.py echo  COM5      # placa com echo_bot gravado
    python tools/testes_aula10.py txrx  COM5      # placa com txrx_5s gravado

Os logs vao para 02-comunicacao-uart/docs/evidence/{echo_bot,async_api}/.
"""
import sys
import time
from pathlib import Path

import serial

RAIZ = Path(__file__).resolve().parent.parent / "02-comunicacao-uart" / "docs" / "evidence"


def le_tudo(s, espera):
    fim = time.time() + espera
    dados = b""
    while time.time() < fim:
        dados += s.read(s.in_waiting or 1)
    return dados.decode(errors="replace")


def echo(porta):
    casos = [
        ("ct1", "Eco basico", b"Hello World!\r"),
        ("ct2", "Linha vazia (so Enter)", b"\r"),
        ("ct3", "Linha longa (50 caracteres, buffer de 32)", b"A" * 25 + b"B" * 25 + b"\r"),
        ("ct4", "Duas linhas seguidas (fila de mensagens)", b"primeira\rsegunda\r"),
        ("ct5", "Terminal que envia CR+LF no Enter", b"um\r\ndois\r\n"),
    ]
    pasta = RAIZ / "echo_bot"
    pasta.mkdir(parents=True, exist_ok=True)
    with serial.Serial(porta, 115200, timeout=0.1) as s:
        print("Aperte o RESET da placa agora (5 s) para capturar a mensagem inicial...")
        inicial = le_tudo(s, 5)
        (pasta / "ct0_boas_vindas.txt").write_text(inicial, encoding="utf-8")
        print(inicial)
        for nome, desc, envio in casos:
            s.reset_input_buffer()
            s.write(envio)
            resp = le_tudo(s, 1.0)
            texto = f"# {nome.upper()} - {desc}\n> enviado: {envio!r}\n< recebido:\n{resp}\n"
            (pasta / f"{nome}_output.txt").write_text(texto, encoding="utf-8")
            print(texto)


def txrx(porta, duracao=32):
    pasta = RAIZ / "async_api"
    pasta.mkdir(parents=True, exist_ok=True)
    log = ""
    with serial.Serial(porta, 115200, timeout=0.1) as s:
        print(f"Capturando {duracao} s; 'Hello' e enviado 1 s apos cada 'RX is now enabled'.")
        fim = time.time() + duracao
        pendente = None
        while time.time() < fim:
            linha = s.readline().decode(errors="replace")
            if linha:
                carimbo = f"{time.strftime('%H:%M:%S')} | {linha}"
                log += carimbo
                print(carimbo, end="")
                if "RX is now enabled" in linha:
                    pendente = time.time() + 1.0
            if pendente and time.time() >= pendente:
                s.write(b"Hello")
                log += f"{time.strftime('%H:%M:%S')} | >>> PC enviou: Hello\n"
                pendente = None
    (pasta / "txrx_log.txt").write_text(log, encoding="utf-8")
    print(f"\nSalvo em {pasta / 'txrx_log.txt'}")


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] not in ("echo", "txrx"):
        sys.exit(__doc__)
    (echo if sys.argv[1] == "echo" else txrx)(sys.argv[2])
