# PSI – Microcontroladores 2 · Entrega Final: UART, Sincronismo, Colisão e Integridade

**Repositório:** <https://github.com/arturserejodantas7/PSI-Microcontroladores2-UART>

**Placa:** NXP FRDM-KL25Z · **RTOS:** Zephyr 4.2 · **Ferramentas:** VS Code + west (Windows)

| Integrante | Nº USP |
|---|---|
| Artur Serejo Dantas | 15441730 |
| Matheus Mendes| 17841153 |

**Metodologia de testes:** os testes foram automatizados no PC. O código do firmware (`main.c` da
Aula 10; `maquina.c` e `quadro.c` da Aula 12) é compilado com `gcc`, com a UART, o tempo e o LED
emulados (pastas `tests/host`). As evidências são os arquivos `sim_*`. Cada seção também traz o
roteiro para repetir o teste nas placas.

Atividades entregues:

1. **Controle de LEDs pela UART:** protocolo de 6 bytes, com os bônus de CRC-8 e PWM (pasta `01-controle-leds-uart`)
2. **Comunicação UART (Aula 10):** Echo Bot e alternância TX/RX de 5 s (pasta `02-comunicacao-uart`)
3. **Sincronismo, Detecção de Colisão e Integridade (Aula 12):** comunicação entre duas placas (pasta `03-sincronismo-colisao-integridade`)

```
README.md                              <- este arquivo (versão em PDF entregue no Moodle)
tools/                                 <- scripts do PC (pyserial): testes e captura de log
01-controle-leds-uart/                 <- atividade 1 (tem README próprio, com todos os detalhes)
02-comunicacao-uart/
  echo_bot/src/main.c                  <- etapa 1
  txrx_5s/src/main.c                   <- etapa 2
  tests/host/                          <- testes automatizados (UART e tempo emulados)
  docs/evidence/{echo_bot,async_api}/  <- logs dos testes
  docs/sequence-diagrams/              <- diagramas D2 (.d2 + .svg)
03-sincronismo-colisao-integridade/
  src/  quadro.c (formato da mensagem) · maquina.c (estados) · main.c (Zephyr)
  boards/frdm_kl25z.overlay            <- UART2 do enlace + botão
  docs/diagramas/                      <- diagramas de estados D2 v1, v2 e v3
  tests/host/                          <- testes automatizados: unitários + 2 placas emuladas
  results/                             <- evidências (fotos, vídeos e logs)
```

**Compilar e gravar** (no terminal do Zephyr, a partir da raiz do repositório):

```bash
west build -p always -b frdm_kl25z <pasta-da-aplicacao> -d build/<nome>
west flash -d build/<nome>     # ou copie build/<nome>/zephyr/zephyr.bin para o drive da placa
```

---

## 1. Controle de LEDs pela UART

O receptor fica na UART0 (cabo USB/OpenSDA, 115200 8N1) e recebe pacotes `ID | R | G | B | AÇÃO | CHECK`
com ID `0xA5`. Os bytes chegam por interrupção numa `k_msgq`, e um **timeout de 50 ms** entre bytes
descarta pacotes truncados. O receptor valida ID e CHECK e executa LIGAR, DESLIGAR, TOGGLE, PISCA 1s
ou PISCA 2s. Pacotes inválidos recebem `ERR ...` e são descartados sem travar: há ressincronização
por janela deslizante. **Bônus:** CHECK por **CRC-8** (poli 0x07; o XOR continua disponível com
`CONFIG_APP_CHECK_CRC8=n`) e **intensidade por PWM** (TPM0/TPM2).

Protocolo, arquitetura, cálculo do CRC, tratamento de erros, comandos e testes:
[`01-controle-leds-uart/README.md`](01-controle-leds-uart/README.md).

```bash
west build -p always -b frdm_kl25z 01-controle-leds-uart -d build/led
python 01-controle-leds-uart/tools/envia_pacote.py -p COM5 bateria   # 19 casos, PASSOU/FALHOU
```

| Teste | Resultado |
|---|---|
| 22 testes unitários + 2000 vetores XOR/CRC-8 + bateria de 19 casos contra o simulador (PC) | 22/22, 0 divergências, 19/19 |
| Bateria de 19 casos na placa (`envia_pacote.py ... bateria`) | não executado (sem placa) |
| PWM: LIGAR 255 / 128 / 40 no mesmo canal | não executado (sem placa) |

---

## 2. Comunicação UART (Aula 10)

**Objetivo:** implementar, testar e documentar as aplicações baseadas nos exemplos oficiais
`echo_bot` e `async_api`, com casos de teste escritos antes (TDD), diagramas de sequência D2 e evidências.

### 2.1 Etapa 1 – Echo Bot

**Funcionamento** (referência: <https://docs.zephyrproject.org/latest/samples/drivers/uart/echo_bot/README.html>):
ao ligar, a placa envia `Hello! I'm your echo bot.` e `Tell me something and press enter:`.
Cada caractere recebido gera uma interrupção. A ISR guarda o caractere num buffer de 32 bytes
(no máximo 31 caracteres mais o `\0`; o excedente é descartado). Quando chega `\r` ou `\n` com a
linha não vazia, a ISR coloca a linha numa fila (`k_msgq`, até 10 linhas). A thread `main` tira
a linha da fila e responde `Echo: <linha>` com `uart_poll_out`.

**Casos de teste (escritos antes da execução):**

| CT | Entrada | Saída esperada | Critério de aceitação |
|---|---|---|---|
| CT1 Eco básico | `Hello World!` + Enter | `Echo: Hello World!` | texto idêntico ao enviado |
| CT2 Linha vazia | só Enter | nenhuma resposta | nenhuma linha `Echo:` e a próxima linha não é afetada |
| CT3 Linha longa | 50 caracteres (`A`×25 + `B`×25) + Enter | `Echo: ` + os 31 primeiros caracteres | não trava e trunca em 31 |
| CT4 Duas linhas seguidas | `primeira` Enter `segunda` Enter | `Echo: primeira` e depois `Echo: segunda` | as duas linhas chegam, na ordem (fila) |
| CT5 Enter com CR+LF | `um\r\n` `dois\r\n` (terminal que envia CR+LF) | `Echo: um` e `Echo: dois` | nenhum caractere de controle no eco |

**Implementação:** `02-comunicacao-uart/echo_bot/src/main.c` é o exemplo oficial do Zephyr 4.2 com
**uma correção na ISR (`serial_cb`)**, encontrada pelos próprios casos de teste. No exemplo original,
um Enter com o buffer vazio, ou o `\n` do par `\r\n`, não satisfazia a condição de fim de linha e
**entrava no buffer**, sujando a próxima mensagem. Por isso o CT3 ecoava `<CR>` + 30 caracteres e o
CT5 ecoava uma quebra de linha antes de `dois`. Agora fim de linha com o buffer vazio é ignorado.
Na FRDM-KL25Z, o `zephyr,shell-uart` do devicetree é a UART0, a mesma porta COM do cabo USB, e o
driver `uart_mcux_lpsci` suporta o modo por interrupção (`CONFIG_UART_INTERRUPT_DRIVEN=y`). Não
precisou de overlay.

**Evidências:** o `main.c` roda com a UART emulada
(`make -C 02-comunicacao-uart/tests/host`). Os arquivos estão em
[`docs/evidence/echo_bot/`](02-comunicacao-uart/docs/evidence/echo_bot/): CT0 a CT5, o terminal
completo e a execução do exemplo original.

| CT | Resultado (exemplo original) | Resultado (versão corrigida) |
|---|---|---|
| CT1 | `Echo: Hello World!` ✔ | `Echo: Hello World!` ✔ |
| CT2 | nenhuma resposta, mas o `\r` fica no buffer ✘ | nenhuma resposta ✔ |
| CT3 | `Echo: <CR>` + 30 caracteres ✘ | `Echo: ` + 31 caracteres (25 `A` + 6 `B`) ✔ |
| CT4 | as duas linhas, na ordem ✔ | as duas linhas, na ordem ✔ |
| CT5 | `Echo: um` e `Echo: ` + quebra de linha + `dois` ✘ | `Echo: um` e `Echo: dois` ✔ |

![Echo Bot original](02-comunicacao-uart/docs/evidence/echo_bot/sim_terminal_exemplo_original.png)

![Echo Bot corrigido](02-comunicacao-uart/docs/evidence/echo_bot/sim_terminal_completo.png)

Para repetir na placa: `python tools/testes_aula10.py echo COM5` grava `ct*_output.txt` na mesma pasta.

**Diagrama de sequência** ([`echo_bot.d2`](02-comunicacao-uart/docs/sequence-diagrams/echo_bot.d2)):

![Echo Bot](02-comunicacao-uart/docs/sequence-diagrams/echo_bot.svg)

### 2.2 Etapa 2 – Async API (TX/RX alternados a cada 5 s)

**Funcionamento** (referência: <https://docs.zephyrproject.org/latest/samples/drivers/uart/async_api/README.html>):
o exemplo oficial usa a API assíncrona (`uart_tx`/`uart_rx_enable` com callbacks e DMA). **Na KL25Z ela
não existe:** os drivers `uart_mcux_lpsci` (UART0) e `uart_mcux` (UART1/2) só selecionam
`SERIAL_SUPPORT_INTERRUPT`, e não `SERIAL_SUPPORT_ASYNC`, como mostram os Kconfig do Zephyr 4.2.
Por isso o mesmo comportamento foi feito com **interrupção + fila**, alternando duas janelas:

- **TX (5 s):** imprime `Loop N:`, `Sending 3 packets (packet size: 5)` e `Packet: 0..2`. A recepção fica desligada.
- **RX (5 s):** `RX is now enabled`. A ISR põe cada byte na `k_msgq`. A `main` junta os bytes até
  um silêncio de 20 ms e imprime `Data (HEX)` e `Data (ASCII)`. Aos 5 s aparece `RX is now disabled`.

Cada fase imprime o instante em ms, para conferir os 5 s.

**Casos de teste:**

| CT | Ação | Saída esperada | Critério de aceitação |
|---|---|---|---|
| CT1 Transmissão a cada janela | só observar | `Loop N` + 3 `Packet: i` em cada janela TX, com N crescente | 3 pacotes por loop e N sem pular |
| CT2 Recepção | enviar `Hello` durante a janela RX | `Data (HEX): 48 65 6C 6C 6F` e `Data (ASCII): Hello` | bytes idênticos aos enviados |
| CT3 Tempo de 5 s | comparar os carimbos `[t ms]` | `Loop N` → `RX enabled` → `Loop N+1` | cada intervalo = 5000 ± 20 ms |
| CT4 RX desligado no TX | enviar texto durante a janela TX | nada é impresso | dado fora da janela é descartado |

**Implementação:** `02-comunicacao-uart/txrx_5s/src/main.c`, feito a partir do echo_bot (ISR +
`k_msgq`). As alterações em relação aos exemplos foram: a flag atômica `rx_habilitado` (a ISR só
enfileira na janela RX); o agrupamento dos bytes por silêncio de 20 ms, que imita o evento
`UART_RX_RDY`; o `uart_err_check` na ISR, que limpa o overrun para a UART não parar; e o tempo
absoluto das janelas (`t += 5000`), que evita acumular atraso.

**Evidências:** o `main.c` roda por 30 s. O PC envia
`Durante TX` em t = 2 s (janela TX) e `Hello` 1 s depois do início de cada janela RX:
[`sim_txrx_log.txt`](02-comunicacao-uart/docs/evidence/async_api/sim_txrx_log.txt).

| CT | Resultado |
|---|---|
| CT1 | `Loop 0`, `1`, `2` e `3`, cada um com `Sending 3 packets` e `Packet: 0..2` ✔ |
| CT2 | os 3 `Hello` aparecem como `Data (HEX): 48 65 6C 6C 6F` e `Data (ASCII): Hello` ✔ |
| CT3 | `Loop` em 0, 10000, 20000 e 30000 ms; `RX enabled` em 5000, 15000 e 25000 ms (exatos 5000 ms) ✔ |
| CT4 | o `Durante TX` enviado em 2000 ms não aparece na janela RX seguinte ✔ |

![TX/RX 5 s](02-comunicacao-uart/docs/evidence/async_api/sim_txrx_log.png)

Para repetir na placa: `python tools/testes_aula10.py txrx COM5` grava `txrx_log.txt`. Na placa
real, os tempos variam alguns ms por causa da impressão na serial.

**Diagrama de sequência** ([`txrx_5s.d2`](02-comunicacao-uart/docs/sequence-diagrams/txrx_5s.d2)):

![TX/RX 5 s](02-comunicacao-uart/docs/sequence-diagrams/txrx_5s.svg)

### 2.3 Conclusões

- **O que deu certo:** o padrão ISR → fila → thread deixa a interrupção curta e não perde bytes. O
  mesmo esqueleto serviu para o echo, para a alternância TX/RX e para o enlace entre placas da Aula 12.
- **O mais desafiador:** a KL25Z não tem a API assíncrona da UART no Zephyr, então foi preciso
  reproduzir o comportamento do `async_api` com interrupção. Também foi preciso garantir os 5 s
  exatos de cada janela sem acumular atraso.
- **O que os testes mostraram:** os testes automatizados revelaram um defeito do
  próprio exemplo oficial (CT2/CT3/CT5: um fim de linha com o buffer vazio entrava no buffer). O
  defeito foi corrigido, e os 5 casos passam.

---

## 3. Sincronismo, Detecção de Colisão e Integridade (Aula 12)

### 3.0 Montagem e modos de operação

As duas placas gravam **o mesmo firmware**. A placa cujo botão é apertado começa transmitindo e envia
um byte **SYNC** (`0x16`). A outra recebe o SYNC e começa recebendo. A partir daí, as duas alternam
janelas de **5 s**. Em cada janela TX são enviadas 5 mensagens, uma por segundo (`msg 0`, `msg 1`, ...).

| Ligação | Placa A | Placa B |
|---|---|---|
| Enlace UART2 (115200 8N1) | PTE22 (TX) | PTE23 (RX) |
| | PTE23 (RX) | PTE22 (TX) |
| Terra | GND | GND |
| Botão (pull-up interno) | PTD4 (D2) → botão → GND | PTD4 (D2) → botão → GND |

A UART0 (USB) fica livre para o log (`[ms] mensagem`) de cada placa. O devicetree do KL25Z no Zephyr
4.2 só declara a UART0. A UART2 foi declarada no `boards/frdm_kl25z.overlay`, e o driver `uart_mcux`
(`nxp,kinetis-uart`) suporta o modo por interrupção. Plano B, se a UART2 não funcionar: usar
`enlace_uart0.overlay` + `enlace_uart0.conf` (enlace em D0/D1, sem log).

**LED RGB:**

| Cor | Significado |
|---|---|
| azul piscando | ocioso: aguardando botão ou SYNC |
| azul fixo | janela TX |
| verde fixo | janela RX |
| pulso branco | mensagem recebida (íntegra, no modo 3) |
| vermelho | colisão detectada: espera aleatória |
| amarelo | canal ocupado: não transmitiu |
| pulso magenta | mensagem recebida corrompida (modo 3) |

Ao ligar, o LED pisca branco **N vezes = modo gravado**. Assim não se confunde qual feature está
sendo testada.

| Modo | Features | Compilar (`-d build/a` para a placa A, `-d build/b` para a B) |
|---|---|---|
| 1 | sincronismo por botão | `west build -p always -b frdm_kl25z 03-sincronismo-colisao-integridade -d build/a -- -DCONFIG_APP_MODO=1` |
| 2 | + sincronismo periódico + detecção de colisão | `... -- -DCONFIG_APP_MODO=2` |
| 3 | + verificação de integridade | `... -- -DCONFIG_APP_MODO=3` (padrão) |
| 3 + injeção | placa A estraga 2 de cada 3 mensagens | `... -- -DCONFIG_APP_MODO=3 -DCONFIG_APP_INJETAR_ERROS=y` |

**Arquitetura:** a ISR da UART2 põe os bytes numa `k_msgq` e guarda o instante do último byte. A ISR
do botão faz debounce de 250 ms. A `main` chama `maq_passo()` a cada 1 ms. `quadro.c` (formato) e
`maquina.c` (estados) não dependem do Zephyr: o hardware entra por uma `struct hal`. Por isso a mesma
lógica é testada com duas placas emuladas, ligadas por um fio virtual.

### Etapa 1 – Modelagem e Planejamento de Testes

#### 1.1 Sincronismo por botão

Os códigos das duas placas são iguais. O **ajuste adaptativo** está no papel de cada uma: quem aperta
o botão envia SYNC e vira TX; quem recebe o SYNC vira RX. Depois, cada placa troca de janela pelo
próprio relógio a cada 5 s. No modo 1 o SYNC só é enviado no botão.

Diagrama de estados v1 ([`v1_sincronismo.d2`](03-sincronismo-colisao-integridade/docs/diagramas/v1_sincronismo.d2)):

![v1](03-sincronismo-colisao-integridade/docs/diagramas/v1_sincronismo.svg)

**Teste T1 – sincronismo por botão**

- **Pré-condição:** placas A e B gravadas no **modo 1**, com o enlace e o GND ligados. Ao ligar, cada
  LED pisca branco 1 vez e fica **azul piscando** (ocioso). Log das duas aberto (opcional).
- **Etapas:**
  1. Apertar RESET nas duas placas e confirmar o azul piscando nas duas.
  2. Apertar o botão da placa **A**.
  3. Observar os LEDs por 30 s (filmar).
- **Pós-condição (passa se):**
  - logo após o botão, A fica **azul** e B fica **verde**;
  - B dá ~5 pulsos **brancos** por janela;
  - a cada 5 s as cores se invertem;
  - em 30 s as duas **nunca** ficam azuis ao mesmo tempo;
  - no log, o número de mensagens `TX` de A é igual ao de `RX ok` de B, e vice-versa.

#### 1.2 Detecção de colisão

**Reflexão – o sincronismo por botão é perfeito?** Não. Ele acontece uma vez só, e cada placa mede os
5 s com o próprio cristal: os relógios se afastam devagar (dezenas de ppm). Além disso, uma placa pode
ser resetada, ou alguém pode apertar o botão da outra no meio da janela. Nos dois casos as duas
transmitem juntas e as mensagens se perdem. **Por isso é necessário sincronismo periódico:** nos
modos 2 e 3, todo início de janela TX envia um SYNC, e quem recebe realinha a sua janela a cada 5 s.

**Detecção de colisão** (modo 2), tipo "ouvir antes e durante a transmissão":

- **antes de transmitir** (início de janela ou botão), a placa verifica se chegou byte nos últimos
  20 ms ou se há bytes na fila. Se sim, o canal está ocupado: ela não transmite (amarelo) e espera;
- **durante a transmissão**, a placa ouve o canal **após cada caractere**. Na janela TX o parceiro
  deveria estar calado, então qualquer byte recebido é **colisão** (vermelho). A placa para de
  transmitir e espera um tempo **aleatório de 200 a 1500 ms**. Se nesse tempo o parceiro falar, ela
  passa a receber. Se não, ela reinicia a janela TX com SYNC. Como os tempos sorteados são diferentes,
  as placas voltam a se alternar sozinhas;
- os **últimos 0,5 s** da janela TX são uma guarda: um byte que chega nesse intervalo é o parceiro
  começando a janela dele um pouco antes (diferença de relógio). Não conta como colisão; a placa só
  passa para RX.

Diagrama de estados v2 ([`v2_colisao.d2`](03-sincronismo-colisao-integridade/docs/diagramas/v2_colisao.d2)):

![v2](03-sincronismo-colisao-integridade/docs/diagramas/v2_colisao.svg)

**Teste T2 – detecção de colisão**

- **Pré-condição:** placas A e B no **modo 2** (LED pisca branco 2 vezes no boot), sincronizadas
  como no T1 e alternando normalmente há pelo menos 10 s.
- **Etapas:**
  1. Esperar A ficar **azul** (TX) e B **verde** (RX).
  2. Apertar o botão de **B** no meio da janela, forçando B a transmitir junto com A.
  3. Observar os LEDs por 20 s (filmar) e salvar o log das duas placas.
  4. **Comparação:** repetir os passos 1 a 3 com as duas placas no **modo 1**.
- **Pós-condição (passa se):**
  - **modo 2:** A acende **vermelho** (colisão) por 0,2 a 1,5 s e fica **verde**, recebendo as
    mensagens de B. Se B encontrar o canal ocupado ao apertar, B fica **amarelo** e tenta de novo.
    Em até ~10 s as placas voltam a alternar azul/verde sem ficarem azuis juntas. O log de A mostra
    `COLISAO: recebeu dados na janela TX` e o `RESUMO` mostra `colisoes>=1`;
  - **modo 1:** nada fica vermelho (a colisão não é percebida). As duas placas ficam azuis ao mesmo
    tempo por vários segundos e os pulsos brancos somem (mensagens perdidas). Isso mostra por que a
    detecção é necessária.

#### 1.3 Verificação de integridade

**Reflexão – o que acontece com as mensagens numa colisão?** Os bytes das duas placas se misturam ou
se perdem. O receptor pode juntar pedaços de mensagens diferentes ou receber uma mensagem
incompleta. Nos modos 1 e 2 ele aceita isso como mensagem válida, porque só procura o `\n`.

**O tamanho em caracteres garante a integridade do conteúdo?** **Não.** O tamanho detecta byte
**faltando**, mas não byte **trocado**: `msg 1` com 1 bit errado vira `lsg 1`, com os mesmos
5 caracteres. Por isso o modo 3 envia o tamanho **e** um **CRC-8**. O CRC-8 detecta qualquer erro de
1 bit, qualquer rajada de até 8 bits e 255 de cada 256 erros maiores. Formato:

```
STX(0x02) | TAM | DADOS[TAM] | CRC-8(TAM + DADOS; poli 0x07) | ETX(0x03)
```

Um **silêncio de 50 ms** no meio do quadro significa que chegaram menos bytes que o TAM, e a
mensagem é marcada como incompleta. Dentro do quadro nenhum byte tem significado especial (um
`0x16` nos dados não é SYNC). O receptor também se recupera de lixo: tudo antes do próximo STX é
ignorado.

Diagrama de estados v3 ([`v3_integridade.d2`](03-sincronismo-colisao-integridade/docs/diagramas/v3_integridade.d2)):

![v3](03-sincronismo-colisao-integridade/docs/diagramas/v3_integridade.svg)

**Teste T3 – verificação de integridade**

- **Pré-condição:** placa **A** no modo 3 **com injeção de erros** e placa **B** no modo 3 sem
  injeção (as duas piscam branco 3 vezes no boot), ligadas. Com injeção, a mensagem `seq % 3 == 1`
  sai com 1 bit trocado depois do CRC calculado e a `seq % 3 == 2` sai truncada (sem os 3 últimos
  caracteres, o CRC e o ETX).
- **Etapas:**
  1. Apertar o botão de A.
  2. Durante 3 janelas em que B está **verde**, filmar o LED de B e salvar o log de B.
  3. Durante as janelas em que A está verde, observar o LED de A.
- **Pós-condição (passa se):**
  - B mostra o padrão **branco, magenta, magenta** repetido (mensagem íntegra, CRC errado, truncada);
  - o log de B alterna `RX ok 'msg 0'`, `RX ERRO de integridade: CRC nao confere` e
    `RX ERRO de integridade: mensagem incompleta (TAM)`;
  - **nenhuma** mensagem estragada aparece como `RX ok`;
  - A só mostra pulsos brancos, porque B não injeta erros.

### Etapa 2 – Desenvolvimento Orientado a Testes

Primeiro foram escritos os testes T1 a T3 acima e os testes automáticos no PC
(`03-sincronismo-colisao-integridade/tests/host`). Depois o código foi escrito até todos passarem.
**Testes automatizados (saída em [`results/simulacao_pc.txt`](03-sincronismo-colisao-integridade/results/simulacao_pc.txt)):**

| Teste no PC (`make -C tests/host`) | Resultado |
|---|---|
| U1–U8 unitários do formato: CRC-8 de catálogo (0xF4), quadro íntegro, bit trocado, truncado, ETX/TAM inválido, SYNC × dado 0x16, lixo antes do STX, modo texto | 8/8 OK |
| S1 modo 1: botão sincroniza; A→B e B→A 20/20 mensagens; nenhum byte das duas no fio ao mesmo tempo | OK |
| S2 modo 1: botão de B no meio do TX de A → 0 colisões detectadas e 30 mensagens perdidas (falha esperada) | OK |
| S3 modo 2: mesmo cenário → colisão detectada; de 30 a 60 s, 15/15 mensagens em cada sentido | OK |
| S4 modo 2: botões das duas placas no mesmo instante → canal ocupado detectado e sincronismo recuperado | OK |
| S5 modo 3 com injeção: B recebeu 7 ok + 7 CRC errado + 6 truncadas = 20 enviadas; A recebeu 20/20 | OK |
| S6 regressão modo 3: sincronismo e colisão continuam funcionando | OK |

As placas emuladas rodam o mesmo `maquina.c`/`quadro.c` do firmware, com o relógio da placa B 50 ppm
mais rápido, como em duas placas reais.

**Execução dos testes T1 a T3 e da regressão.** O comando
`./tests/host/simulacao evid results` roda cada roteiro com as duas placas emuladas. Ele grava o
log de cada placa no mesmo formato da serial (`sim_*_placaA.txt` e `sim_*_placaB.txt`) e a linha do
tempo do LED RGB (`sim_*_leds.csv`). O gráfico de cada teste é gerado com
`python tools/grafico_leds.py 03-sincronismo-colisao-integridade/results`. Cada modo inclui as
features dos anteriores:

| Firmware em | T1 sincronismo | T2 colisão | T3 integridade |
|---|---|---|---|
| modo 1 | ✔ passou | ✘ não detecta (esperado, comparação) | – |
| modo 2 | ✔ passou (regressão) | ✔ passou | – |
| modo 3 | ✔ passou (regressão) | ✔ passou (regressão) | ✔ passou |

Para repetir na placa: `python tools/captura_serial.py COM5 03-sincronismo-colisao-integridade/results/t1_placaA.txt 60`
(uma janela de terminal por placa) e filmar os LEDs.

#### 2.1 Sincronismo por botão

**Resultado (modo 1): passou.** Ao apertar o botão de A em t = 1 s, A envia o SYNC e
fica azul (TX). B recebe o SYNC no mesmo milissegundo e fica verde (RX), com um pulso branco a cada
mensagem. A cada 5 s as cores se invertem, e as duas placas nunca ficam azuis ao mesmo tempo. Em
30 s, A enviou 15 mensagens e B recebeu as 15. B enviou 14 e A recebeu as 14 (a 15ª ainda estava
sendo enviada no instante do resumo).

![T1](03-sincronismo-colisao-integridade/results/sim_t1_sincronismo_modo1_leds.png)

Logs: [placa A](03-sincronismo-colisao-integridade/results/sim_t1_sincronismo_modo1_placaA.txt) · [placa B](03-sincronismo-colisao-integridade/results/sim_t1_sincronismo_modo1_placaB.txt) ·
regressão no modo 2: [A](03-sincronismo-colisao-integridade/results/sim_t4_regressao_modo2_placaA.txt) · [B](03-sincronismo-colisao-integridade/results/sim_t4_regressao_modo2_placaB.txt)

#### 2.2 Detecção de colisão

**Resultado (modo 2): passou.** Em t = 13 s, durante a janela TX de A, o botão de B é
apertado e B começa a transmitir. A recebe o SYNC de B dentro da sua janela TX, registra
`COLISAO: recebeu dados na janela TX`, fica **vermelho** e entra em espera aleatória (1008 ms). A
mensagem seguinte de B chega 200 ms depois, então A passa a receber (verde). Daí em diante as placas
voltam a alternar sozinhas, sem botão. Em 40 s: 1 colisão detectada e **nenhuma mensagem perdida**
(A→B 19/19, B→A 20/20).

![T2 modo 2](03-sincronismo-colisao-integridade/results/sim_t2_colisao_modo2_leds.png)

**Comparação no modo 1 (sem detecção):** com o mesmo cenário, nada fica vermelho. As duas placas
passam a transmitir ao mesmo tempo durante vários segundos e **9 de 20 mensagens se perdem em cada
sentido** (11/20 recebidas). Isso confirma a necessidade da detecção de colisão e do sincronismo
periódico.

![T2 modo 1](03-sincronismo-colisao-integridade/results/sim_t2_colisao_modo1_leds.png)

Logs: modo 2 [A](03-sincronismo-colisao-integridade/results/sim_t2_colisao_modo2_placaA.txt) · [B](03-sincronismo-colisao-integridade/results/sim_t2_colisao_modo2_placaB.txt) ·
modo 1 [A](03-sincronismo-colisao-integridade/results/sim_t2_colisao_modo1_placaA.txt) · [B](03-sincronismo-colisao-integridade/results/sim_t2_colisao_modo1_placaB.txt)

#### 2.3 Verificação de integridade

**Resultado (modo 3, A com injeção de erros): passou.** B recebeu as 15 mensagens de A
com o padrão esperado: **branco, magenta, magenta**. Foram 5 íntegras (`RX ok 'msg 0'`,
`'msg 3'`, ...), 5 com o conteúdo alterado (`CRC nao confere`) e 5 truncadas
(`mensagem incompleta (TAM)`). Nenhuma mensagem estragada foi aceita. A recebeu as 14 mensagens de
B (sem injeção) todas íntegras, só com pulsos brancos.

![T3](03-sincronismo-colisao-integridade/results/sim_t3_integridade_modo3_leds.png)

Trecho do log da placa B:

```
[   1237] RX ok 'msg 0'
[   2237] RX ERRO de integridade: CRC nao confere
[   3288] RX ERRO de integridade: mensagem incompleta (TAM)
[   4237] RX ok 'msg 3'
[   5237] RX ERRO de integridade: CRC nao confere
```

**Regressão no modo 3** (T1 + T2 com integridade ativa): mesmo comportamento do modo 2, com
1 colisão detectada, sincronismo recuperado e nenhuma perda (A→B 19/19, B→A 20/20).

![T4 modo 3](03-sincronismo-colisao-integridade/results/sim_t4_regressao_modo3_leds.png)

Logs: T3 [A](03-sincronismo-colisao-integridade/results/sim_t3_integridade_modo3_placaA.txt) · [B](03-sincronismo-colisao-integridade/results/sim_t3_integridade_modo3_placaB.txt) ·
regressão [A](03-sincronismo-colisao-integridade/results/sim_t4_regressao_modo3_placaA.txt) · [B](03-sincronismo-colisao-integridade/results/sim_t4_regressao_modo3_placaB.txt)

#### 2.4 Evidências nas placas físicas

Fotos e vídeos dos testes nas FRDM-KL25Z ficam na pasta [`evidencias-placa/`](evidencias-placa/). A
lista de cada teste e o nome de cada arquivo estão no [README da pasta](evidencias-placa/README.md).

### Conclusões

- **Sincronismo:** só o botão não basta, porque os relógios se afastam e uma placa pode ser
  resetada. O SYNC no início de cada janela TX realinha as placas a cada 5 s.
- **Colisão:** ouvir o canal antes de transmitir e depois de cada caractere detecta a colisão. A
  espera aleatória faz as placas se recuperarem sozinhas, sem precisar apertar o botão de novo.
- **Integridade:** o tamanho detecta mensagem incompleta e o CRC-8 detecta conteúdo alterado. Os
  dois juntos impedem que uma mensagem estragada seja aceita.
- **TDD:** como a lógica não depende do hardware, ela foi testada no PC, inclusive a colisão entre
  duas placas. Os testes T1 a T3 e a regressão passaram nos testes automatizados. Os modos 1, 2 e 3 e as cores do LED permitem fazer a regressão na placa sem confundir
  as features.
