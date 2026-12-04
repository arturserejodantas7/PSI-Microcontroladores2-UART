# Testes no PC (gcc): make -C tests/host
CFLAGS = -std=c11 -Wall -Wextra -Werror -O1
SRC = ../../src

all: teste_quadro simulacao
	./teste_quadro
	./simulacao

teste_quadro: teste_quadro.c $(SRC)/quadro.c
	$(CC) $(CFLAGS) -o $@ $^

simulacao: simulacao.c $(SRC)/maquina.c $(SRC)/quadro.c
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f teste_quadro simulacao

.PHONY: all clean
