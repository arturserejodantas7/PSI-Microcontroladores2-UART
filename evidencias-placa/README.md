# Evidências nas placas físicas (FRDM-KL25Z)


| Vídeo | O que mostra | Relação com este trabalho |
|---|---|---|
| [`TesteUmBotao.mp4`](TesteUmBotao.mp4) | Sincronismo por botão: as placas alternam TX/RX de forma consistente | T1 – sincronismo por botão |
| [`TesteComunicacao.mp4`](TesteComunicacao.mp4) | Alternância TX/RX funcionando, vista pelo terminal serial | Aula 10 – TX/RX de 5 s |
| [`TesteEnvioRecebimento.mp4`](TesteEnvioRecebimento.mp4) | Envio de uma mensagem padrão, recebida pela UART das duas placas | Comunicação entre as placas |
| [`TesteCicloBasico.mp4`](TesteCicloBasico.mp4) | Ciclo completo sem perda de dados, com os estados corretos | T1 + T3 – ciclo e integridade |
| [`TesteColisao.mp4`](TesteColisao.mp4) | Colisão provocada; as placas detectam e se reinicializam | T2 – detecção de colisão |
| [`TesteConexaoRompida.mp4`](TesteConexaoRompida.mp4) | Fio desconectado: as placas não entram em conflito | Pergunta "e se o fio soltar?" |
| [`TesteReinicializacaoForcada.mp4`](TesteReinicializacaoForcada.mp4) | Reset de uma placa: só volta ao normal após apertar o botão da outra (resultado parcial) | Motivação do sincronismo periódico |
