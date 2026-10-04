CC = gcc
CFLAGS = -Wall -Wextra -std=gnu11 -O2
SIM_SRC = ../../simulador_completo/src
EXECUTOR = bin/executa
FONTES = executa.c $(SIM_SRC)/cpu.c $(SIM_SRC)/dispositivos.c \
	$(SIM_SRC)/memoria.c $(SIM_SRC)/objeto.c $(SIM_SRC)/instrucao.c

all: $(EXECUTOR)

$(EXECUTOR): $(FONTES) $(wildcard $(SIM_SRC)/*.h)
	mkdir -p bin
	$(CC) $(CFLAGS) -I$(SIM_SRC) -o $@ $(FONTES)

rodar-todos:
	bash rodar_todos.sh

clean:
	rm -f $(EXECUTOR)

.PHONY: all rodar-todos clean
