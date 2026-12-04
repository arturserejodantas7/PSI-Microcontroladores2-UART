# PSI – Microcontroladores 2 · Entrega Final: UART, Sincronismo, Colisão e Integridade

**Repositório:** <https://github.com/arturserejodantas7/PSI-Microcontroladores2-UART>

**Placa:** NXP FRDM-KL25Z · **Sistema:** Zephyr RTOS 4.2 · **Ferramentas:** VS Code + west

| Integrante | Nº USP |
|---|---|
| Artur Serejo Dantas | 15441730 |
| Matheus Mendes | 17841153 |

**Como os testes foram feitos:** além dos roteiros para as placas, cada código foi testado de forma
automática no computador: o código do firmware roda com a porta serial, o tempo e o LED imitados
por software (pastas `tests/host`). Os resultados desses testes são os arquivos `sim_*`. As fotos e
os vídeos das placas ficam em [`evidencias-placa/`](evidencias-placa/).

| Pasta | Atividade |
|---|---|
| `01-controle-leds-uart/` | 1. Controle de LEDs pela UART |
| `02-comunicacao-uart/` | 2. Comunicação UART – Echo Bot e TX/RX de 5 s (Aula 10) |
| `03-sincronismo-colisao-integridade/` | 3. Sincronismo, colisão e integridade entre duas placas (Aula 12) |
| `tools/` | scripts do computador para rodar os testes e salvar os logs |
| `evidencias-placa/` | fotos e vídeos dos testes nas placas |

**Compilar e gravar:** `west build -p always -b frdm_kl25z <pasta> -d build/<nome>` e depois
`west flash -d build/<nome>` (ou copiar o `zephyr.bin` para o drive da placa).

---

## 1. Controle de LEDs pela UART

O computador envia pacotes de 6 bytes pelo cabo USB: `ID | R | G | B | AÇÃO | CHECK`. A placa:

- lê os bytes com um tempo limite de 50 ms (pacote incompleto é descartado);
- confere o **ID** (`0xA5`) e o **CHECK**;
- executa a ação: ligar, desligar, inverter, piscar a cada 1 s ou a cada 2 s;
- responde `OK` ou `ERR ...` e **nunca trava** com pacote errado.

**Bônus feitos:** CHECK por **CRC-8**, que detecta mais erros que o XOR (o XOR continua disponível), e
**brilho ajustável por PWM**.

Detalhes do protocolo, do cálculo do CRC e dos testes:
[`01-controle-leds-uart/README.md`](01-controle-leds-uart/README.md).

| Teste | Resultado |
|---|---|
| 22 testes da lógica + 2000 comparações de CRC + 19 casos de pacotes (válidos e inválidos) | todos passaram |

---

## 2. Comunicação UART (Aula 10)

### 2.1 Etapa 1 – Echo Bot

**Funcionamento** (referência: [exemplo echo_bot](https://docs.zephyrproject.org/latest/samples/drivers/uart/echo_bot/README.html)):
a placa responde cada linha digitada com `Echo: <linha>`. Cada caractere chega por interrupção e
vai para um buffer. No Enter, a linha vai para uma fila, e o programa principal a devolve.

**Casos de teste (escritos antes da execução):**

| CT | Entrada | Saída esperada |
|---|---|---|
| CT1 Eco básico | `Hello World!` + Enter | `Echo: Hello World!` |
| CT2 Linha vazia | só Enter | nada, e a próxima linha não é afetada |
| CT3 Linha longa | 50 caracteres + Enter | `Echo: ` + os 31 primeiros (o buffer tem 32) |
| CT4 Duas linhas seguidas | `primeira` e `segunda` | as duas respostas, na ordem |
| CT5 Enter com CR+LF | `um` e `dois` (terminal que envia CR+LF) | `Echo: um` e `Echo: dois` |

**Implementação:** [`echo_bot/src/main.c`](02-comunicacao-uart/echo_bot/src/main.c) é o exemplo
oficial com **uma correção**. Os testes mostraram que um Enter com a linha vazia (CT2) ou o `\n`
de um Enter CR+LF (CT5) ficava guardado no buffer e "sujava" a mensagem seguinte. Agora esse Enter
vazio é ignorado.

**Evidências** ([pasta](02-comunicacao-uart/docs/evidence/echo_bot/)):

| CT | Exemplo original | Versão corrigida |
|---|---|---|
| CT1 | ✔ | ✔ |
| CT2 | ✘ o Enter fica guardado | ✔ |
| CT3 | ✘ `Echo: <CR>` + 30 caracteres | ✔ 31 caracteres |
| CT4 | ✔ | ✔ |
| CT5 | ✘ quebra de linha antes de `dois` | ✔ |

![Echo Bot original](02-comunicacao-uart/docs/evidence/echo_bot/sim_terminal_exemplo_original.png)

![Echo Bot corrigido](02-comunicacao-uart/docs/evidence/echo_bot/sim_terminal_completo.png)

**Diagrama de sequência** ([`echo_bot.d2`](02-comunicacao-uart/docs/sequence-diagrams/echo_bot.d2)):

![Echo Bot](02-comunicacao-uart/docs/sequence-diagrams/echo_bot.svg)

### 2.2 Etapa 2 – Async API (TX e RX alternados a cada 5 s)

**Funcionamento** (referência: [exemplo async_api](https://docs.zephyrproject.org/latest/samples/drivers/uart/async_api/README.html)):
a placa alterna duas janelas de 5 s.

- **TX:** envia `Loop N:` e 3 pacotes (`Packet: 0..2`).
- **RX:** mostra o que chegar, em hexadecimal e em texto.

A KL25Z não tem a versão "assíncrona" da UART no Zephyr. Por isso o mesmo comportamento foi feito
com interrupção + fila, como no echo_bot.

**Casos de teste:**

| CT | Ação | Saída esperada |
|---|---|---|
| CT1 Transmissão | só observar | `Loop N` + 3 pacotes a cada janela TX, com N crescente |
| CT2 Recepção | enviar `Hello` na janela RX | `Data (HEX): 48 65 6C 6C 6F` e `Data (ASCII): Hello` |
| CT3 Tempo | comparar os horários impressos | cada janela dura 5000 ms |
| CT4 RX desligado no TX | enviar texto na janela TX | nada aparece |

**Implementação:** [`txrx_5s/src/main.c`](02-comunicacao-uart/txrx_5s/src/main.c). Ele usa uma
"chave" que liga a recepção só na janela RX e junta os bytes até 20 ms de silêncio. Os horários das
janelas são fixos, para não acumular atraso.

**Evidências** ([log](02-comunicacao-uart/docs/evidence/async_api/sim_txrx_log.txt)):

- **CT1 ✔:** apareceram `Loop 0` a `3`, cada um com 3 pacotes.
- **CT2 ✔:** os 3 `Hello` enviados apareceram certos.
- **CT3 ✔:** as janelas começaram em 0, 5000, 10000 ms e assim por diante.
- **CT4 ✔:** o texto enviado na janela TX foi descartado.

![TX/RX 5 s](02-comunicacao-uart/docs/evidence/async_api/sim_txrx_log.png)

**Diagrama de sequência** ([`txrx_5s.d2`](02-comunicacao-uart/docs/sequence-diagrams/txrx_5s.d2)):

![TX/RX 5 s](02-comunicacao-uart/docs/sequence-diagrams/txrx_5s.svg)

### 2.3 Conclusões

- **O que deu certo:** o esquema interrupção → fila → programa principal funcionou nos dois
  programas e foi reaproveitado na Aula 12.
- **O mais desafiador:** imitar a API assíncrona, que a KL25Z não tem, e manter as janelas com
  exatamente 5 s. Os testes também acharam um defeito no próprio exemplo oficial, que foi corrigido.

---

## 3. Sincronismo, Colisão e Integridade (Aula 12)

### 3.0 Montagem

As duas placas gravam **o mesmo programa**. Quem aperta o botão começa transmitindo e avisa a
outra com um byte de sincronismo (**SYNC**). A outra começa recebendo. Depois elas se revezam a cada
5 s, e quem está transmitindo envia uma mensagem por segundo (`msg 0`, `msg 1`, ...).

| Ligação | Placa A | Placa B |
|---|---|---|
| Comunicação (UART2) | PTE22 → | → PTE23 |
| | PTE23 ← | ← PTE22 |
| Terra | GND | GND |
| Botão | D2 → botão → GND | D2 → botão → GND |

| Cor do LED | Significado |
|---|---|
| azul piscando | esperando o botão |
| azul | transmitindo |
| verde | recebendo |
| piscada branca | mensagem recebida certa |
| vermelho | colisão detectada |
| amarelo | canal ocupado: esperou para transmitir |
| piscada magenta | mensagem recebida com erro |

Ao ligar, o LED pisca branco **N vezes = modo gravado**:

| Modo | O que faz | Compilar com |
|---|---|---|
| 1 | só sincronismo por botão | `-- -DCONFIG_APP_MODO=1` |
| 2 | + sincronismo a cada janela + detecção de colisão | `-- -DCONFIG_APP_MODO=2` |
| 3 | + verificação de integridade | `-- -DCONFIG_APP_MODO=3` |
| 3 com erros | a placa A estraga 2 de cada 3 mensagens (para o teste T3) | `-- -DCONFIG_APP_MODO=3 -DCONFIG_APP_INJETAR_ERROS=y` |

### Etapa 1 – Modelagem e Planejamento de Testes

#### 1.1 Sincronismo por botão

O código é o mesmo nas duas placas. O ajuste está no papel de cada uma: quem aperta o botão vira
"transmissor", e quem recebe o SYNC vira "receptor".

![v1](03-sincronismo-colisao-integridade/docs/diagramas/v1_sincronismo.svg)

**Teste T1:**

- **Pré-condição:** as duas placas no modo 1, ligadas entre si e com o LED azul piscando.
- **Etapas:**
  1. Apertar o botão da placa A.
  2. Observar os LEDs por 30 s.
- **Pós-condição:**
  - A fica azul e B fica verde, com uma piscada branca a cada mensagem;
  - as cores se invertem a cada 5 s;
  - as duas nunca ficam azuis ao mesmo tempo.

#### 1.2 Detecção de colisão

**O sincronismo por botão é perfeito?** Não. Ele acontece uma vez só, e cada placa conta o tempo
com o próprio relógio, que se afasta aos poucos. Além disso, alguém pode resetar uma placa ou
apertar o botão da outra no meio do caminho. **Por isso é preciso sincronismo periódico:** nos modos
2 e 3, toda janela de transmissão começa com um SYNC, e a outra placa se realinha.

**Detecção de colisão:**

- **antes de transmitir,** a placa escuta o canal: se alguém falou nos últimos 20 ms, ela não
  transmite e fica **amarela**;
- **depois de cada caractere enviado,** ela escuta de novo: se chegou algo, as duas estão falando
  juntas (**colisão**). Ela para, fica **vermelha** e espera um tempo sorteado (0,2 a 1,5 s);
- como cada placa sorteia um tempo diferente, uma delas volta primeiro e a outra passa a receber.
  O revezamento se recupera sozinho.

![v2](03-sincronismo-colisao-integridade/docs/diagramas/v2_colisao.svg)

**Teste T2:**

- **Pré-condição:** as duas placas no modo 2, já sincronizadas (T1).
- **Etapas:**
  1. Com A azul (transmitindo), apertar o botão de B.
  2. Observar por 20 s.
  3. Repetir no modo 1, para comparar.
- **Pós-condição:**
  - **modo 2:** A fica vermelha (colisão), depois verde, e as placas voltam a se revezar sozinhas;
  - **modo 1:** nada detecta a colisão, as duas ficam azuis juntas e mensagens se perdem.

#### 1.3 Verificação de integridade

**O que acontece numa colisão?** As mensagens chegam misturadas ou pela metade.

**Só o tamanho basta?** Não. O tamanho mostra quando falta caractere, mas não quando um caractere
foi trocado: `msg 1` com um erro vira `lsg 1`, com o mesmo tamanho. Por isso o modo 3 envia o
**tamanho** e também um **CRC-8**, uma "assinatura" do conteúdo que muda se qualquer bit mudar:

```
INÍCIO | TAMANHO | MENSAGEM | CRC-8 | FIM
```

Se a mensagem parar no meio (50 ms sem chegar nada), ela é marcada como incompleta.

![v3](03-sincronismo-colisao-integridade/docs/diagramas/v3_integridade.svg)

**Teste T3:**

- **Pré-condição:** placa A no modo 3 com erros e placa B no modo 3 normal, ligadas.
- **Etapas:**
  1. Apertar o botão de A.
  2. Observar o LED de B enquanto ele recebe, por 3 janelas.
- **Pós-condição:**
  - B pisca branco, magenta, magenta (mensagem certa, conteúdo alterado, mensagem cortada);
  - nenhuma mensagem estragada é aceita;
  - A só pisca branco, porque B não envia erros.

### Etapa 2 – Desenvolvimento Orientado a Testes

Os testes foram escritos antes do código. A lógica das duas placas
([`maquina.c`](03-sincronismo-colisao-integridade/src/maquina.c) e
[`quadro.c`](03-sincronismo-colisao-integridade/src/quadro.c)) foi testada no computador com duas
placas imitadas, ligadas por um "fio" de software. Saída completa:
[`simulacao_pc.txt`](03-sincronismo-colisao-integridade/results/simulacao_pc.txt).

**Regressão:** cada modo inclui os anteriores, e os testes antigos foram repetidos em cada modo novo.

| Modo | T1 sincronismo | T2 colisão | T3 integridade |
|---|---|---|---|
| 1 | ✔ | ✘ não detecta (esperado) | – |
| 2 | ✔ | ✔ | – |
| 3 | ✔ | ✔ | ✔ |

#### 2.1 Sincronismo por botão – passou

Após o botão de A, A transmitiu e B recebeu, revezando a cada 5 s, sem nunca as duas ficarem azuis
juntas. Em 30 s, todas as 15 mensagens de A chegaram a B.

![T1](03-sincronismo-colisao-integridade/results/sim_t1_sincronismo_modo1_leds.png)

Logs: [placa A](03-sincronismo-colisao-integridade/results/sim_t1_sincronismo_modo1_placaA.txt) ·
[placa B](03-sincronismo-colisao-integridade/results/sim_t1_sincronismo_modo1_placaB.txt)

#### 2.2 Detecção de colisão – passou

No modo 2, o botão de B foi apertado aos 13 s, no meio da transmissão de A. A detectou a colisão
(vermelho), esperou, passou a receber, e as placas voltaram a se revezar sozinhas. Em 40 s, **nenhuma
mensagem foi perdida**.

![T2 modo 2](03-sincronismo-colisao-integridade/results/sim_t2_colisao_modo2_leds.png)

**Comparação no modo 1:** com o mesmo cenário, ninguém percebeu a colisão, as duas transmitiram
juntas e **9 de 20 mensagens se perderam** em cada sentido.

![T2 modo 1](03-sincronismo-colisao-integridade/results/sim_t2_colisao_modo1_leds.png)

Logs: [modo 2 – A](03-sincronismo-colisao-integridade/results/sim_t2_colisao_modo2_placaA.txt) ·
[modo 2 – B](03-sincronismo-colisao-integridade/results/sim_t2_colisao_modo2_placaB.txt) ·
[modo 1 – A](03-sincronismo-colisao-integridade/results/sim_t2_colisao_modo1_placaA.txt) ·
[modo 1 – B](03-sincronismo-colisao-integridade/results/sim_t2_colisao_modo1_placaB.txt)

#### 2.3 Verificação de integridade – passou

Das 15 mensagens que A enviou, B aceitou as 5 certas e recusou as 10 estragadas: 5 com o conteúdo
alterado e 5 cortadas. O LED mostrou o padrão branco, magenta, magenta.

![T3](03-sincronismo-colisao-integridade/results/sim_t3_integridade_modo3_leds.png)

```
[   1237] RX ok 'msg 0'
[   2237] RX ERRO de integridade: CRC nao confere
[   3288] RX ERRO de integridade: mensagem incompleta (TAM)
[   4237] RX ok 'msg 3'
```

**Regressão no modo 3:** o sincronismo e a colisão continuaram funcionando, sem perda de mensagens.

![Regressão modo 3](03-sincronismo-colisao-integridade/results/sim_t4_regressao_modo3_leds.png)

Logs: [T3 – A](03-sincronismo-colisao-integridade/results/sim_t3_integridade_modo3_placaA.txt) ·
[T3 – B](03-sincronismo-colisao-integridade/results/sim_t3_integridade_modo3_placaB.txt) ·
[regressão modo 2 – A](03-sincronismo-colisao-integridade/results/sim_t4_regressao_modo2_placaA.txt) ·
[regressão modo 3 – A](03-sincronismo-colisao-integridade/results/sim_t4_regressao_modo3_placaA.txt)

#### 2.4 Evidências nas placas físicas

Fotos e vídeos dos testes nas FRDM-KL25Z ficam na pasta [`evidencias-placa/`](evidencias-placa/). A
lista de cada teste e o nome de cada arquivo estão no [README da pasta](evidencias-placa/README.md).

### Conclusões

- **Sincronismo:** só o botão não basta. O SYNC no começo de cada janela mantém as placas alinhadas.
- **Colisão:** escutar o canal antes e durante a transmissão detecta a colisão, e a espera sorteada
  faz as placas se recuperarem sozinhas.
- **Integridade:** o tamanho pega mensagem incompleta e o CRC-8 pega conteúdo alterado. Juntos,
  nenhuma mensagem estragada é aceita.
- **Testes:** escrever os testes antes ajudou a achar erros cedo, inclusive no exemplo oficial do
  echo_bot. Os modos 1, 2 e 3 permitiram testar cada parte sem confundir.
