#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
extern uint32_t sim_agora;
extern FILE *sim_saida[2]; /* [0] = arquivo do caso de teste, [1] = log completo */
void sim_recebe(const void *dados, size_t n);
void sim_tick(void);      /* fornecido pelo harness */
bool sim_alimenta(void);  /* fornecido pelo harness; false = fim da simulacao */
int app_main(void);
