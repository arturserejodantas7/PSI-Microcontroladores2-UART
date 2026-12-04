# Executa o main.c real das duas aplicacoes no PC (UART e tempo simulados)
# e grava as evidencias em ../../docs/evidence/.   Uso: make -C tests/host
CFLAGS = -std=gnu11 -Wall -Wno-unused-parameter -Wno-sign-compare -Ishim -I.
EV = ../../docs/evidence

all: sim_echo sim_txrx
	./sim_echo $(EV)/echo_bot
	./sim_txrx $(EV)/async_api
	@echo "Evidencias da simulacao geradas em docs/evidence/"

echo_app.o: ../../echo_bot/src/main.c
	$(CC) $(CFLAGS) -Dmain=app_main -c -o $@ $<

txrx_app.o: ../../txrx_5s/src/main.c
	$(CC) $(CFLAGS) -Dmain=app_main -c -o $@ $<

sim_echo: harness_echo.c sim_kernel.c echo_app.o
	$(CC) $(CFLAGS) -o $@ $^

sim_txrx: harness_txrx.c sim_kernel.c txrx_app.o
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f sim_echo sim_txrx *.o
