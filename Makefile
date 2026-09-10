# Makefile de nível superior: compila o simulador do Mancha completo e,
# em seguida, o compilador C (compilador_c/ depende do montador de
# simulador_completo/bin/ para montar seus exemplos em .mob).

.PHONY: all simulador_completo compilador_c clean clean-simulador_completo clean-compilador_c

all: simulador_completo compilador_c

# compilador_c usa ../simulador_completo/bin/montador, então precisa
# rodar depois
simulador_completo:
	$(MAKE) -C simulador_completo all

compilador_c: simulador_completo
	$(MAKE) -C compilador_c all

clean: clean-compilador_c clean-simulador_completo

clean-simulador_completo:
	$(MAKE) -C simulador_completo clean

clean-compilador_c:
	$(MAKE) -C compilador_c clean

# atalhos para compilar e executar os programas que são trabalho
# make trabalho ARQ=trabalhos/t2 ou ARQ=trabalhos/t2.c
# make trabalhos (compila todos os arquivos trabalhos/*.c)
# make executar ARQ=trabalhos/t2.c
ARQ ?=
FONTE = $(patsubst %.c,%,$(ARQ)).c
SAIDA = build/$(patsubst %.c,%,$(ARQ))
TRABALHOS = $(wildcard trabalhos/*.c)

.PHONY: trabalho executar trabalhos

trabalho:
	@test -n "$(ARQ)" || { echo "Uso: make trabalho ARQ=trabalhos/nome.c (ou make trabalhos para todos)"; exit 1; }
	@test -f "$(FONTE)" || { echo "Arquivo não encontrado: $(FONTE)"; exit 1; }
	$(MAKE) -C simulador_completo montador
	$(MAKE) -C compilador_c bin/mcc rt/biblioteca.asm
	mkdir -p "$(dir $(SAIDA))"
	./compilador_c/bin/mcc -Icompilador_c/inc "$(FONTE)" -o "$(SAIDA).asm"
	./simulador_completo/bin/montador compilador_c/rt/runtime.asm compilador_c/rt/biblioteca.asm "$(SAIDA).asm" -o "$(SAIDA).mob"

executar: trabalho
	$(MAKE) -C simulador_completo simulador
	./simulador_completo/bin/simulador "$(SAIDA).mob"

trabalhos:
	@set -e; for fonte in $(TRABALHOS); do $(MAKE) trabalho ARQ="$$fonte"; done
