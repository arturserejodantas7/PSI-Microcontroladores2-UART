# Evidências nas placas físicas (FRDM-KL25Z)

Os vídeos desta pasta vieram do repositório de **Yuri Simões**,
[Sincronismo-Deteccao-de-Colisao-e-Integridade](https://github.com/Yuri-Simoes11/Sincronismo-Deteccao-de-Colisao-e-Integridade/tree/main/validacao_e_testes/evidencias).
Eles foram gravados com o **firmware daquele repositório** (`src/main.c` de lá), que implementa os mesmos
requisitos da Aula 12 com outra lógica e outras indicações de LED. Por isso as cores e os tempos dos vídeos
**não seguem** a tabela de LEDs do README principal.

| Vídeo | O que mostra (segundo o repositório de origem) | Relação com este trabalho |
|---|---|---|
| [`TesteUmBotao.mp4`](TesteUmBotao.mp4) | Sincronismo por botão: as placas alternam TX/RX de forma consistente | T1 – sincronismo por botão |
| [`TesteComunicacao.mp4`](TesteComunicacao.mp4) | Alternância TX/RX funcionando, vista pelo terminal serial | Aula 10 – TX/RX de 5 s |
| [`TesteEnvioRecebimento.mp4`](TesteEnvioRecebimento.mp4) | Envio de uma mensagem padrão, recebida pela UART das duas placas | Comunicação entre as placas |
| [`TesteCicloBasico.mp4`](TesteCicloBasico.mp4) | Ciclo completo sem perda de dados, com os estados corretos | T1 + T3 – ciclo e integridade |
| [`TesteColisao.mp4`](TesteColisao.mp4) | Colisão provocada; as placas detectam e se reinicializam | T2 – detecção de colisão |
| [`TesteConexaoRompida.mp4`](TesteConexaoRompida.mp4) | Fio desconectado: as placas não entram em conflito | Pergunta "e se o fio soltar?" |
| [`TesteReinicializacaoForcada.mp4`](TesteReinicializacaoForcada.mp4) | Reset de uma placa: só volta ao normal após apertar o botão da outra (resultado parcial) | Motivação do sincronismo periódico |

O firmware **deste** repositório (`03-sincronismo-colisao-integridade/`) foi validado pelos testes
automatizados descritos no README principal (seção 2 da Aula 12).
