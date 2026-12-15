# Makefile de nível superior: compila o simulador do Mancha completo,
# depois o compilador C, depois a BIOS de brinquedo -- nessa ordem,
# porque compilador_c usa o montador de simulador_completo/bin/, e
# bios_mancha usa TANTO esse montador QUANTO o mcc de compilador_c/bin/
# (seu exemplo exemplos/multitarefa_c/ tem um escalonador escrito em C,
# compilado pelo mcc).

.PHONY: all simulador_completo compilador_c bios_mancha t2 executar-t2 t3 executar-t3 clean clean-simulador_completo clean-compilador_c clean-bios_mancha clean-t2 clean-t3

all: simulador_completo compilador_c bios_mancha t2 t3

simulador_completo:
	$(MAKE) -C simulador_completo all

compilador_c: simulador_completo
	$(MAKE) -C compilador_c all

bios_mancha: simulador_completo compilador_c
	$(MAKE) -C bios_mancha all

clean: clean-t3 clean-t2 clean-compilador_c clean-bios_mancha clean-simulador_completo

clean-simulador_completo:
	$(MAKE) -C simulador_completo clean

clean-compilador_c:
	$(MAKE) -C compilador_c clean

clean-bios_mancha:
	$(MAKE) -C bios_mancha clean

# atalhos para os programas C de trabalhos, ex:
# make trabalho ARQ=T1/t1-gerador-num-aleatorio.c
# make executar ARQ=T1/programa.c
ARQ ?=
FONTE = $(patsubst %.c,%,$(ARQ)).c
SAIDA = build/$(patsubst %.c,%,$(ARQ))

.PHONY: trabalho executar

trabalho:
	@test -n "$(ARQ)" || { echo "Uso: make trabalho ARQ=T1/nome.c"; exit 1; }
	@test -f "$(FONTE)" || { echo "Arquivo não encontrado: $(FONTE)"; exit 1; }
	$(MAKE) -C simulador_completo montador
	$(MAKE) -C compilador_c bin/mcc rt/biblioteca.asm
	mkdir -p "$(dir $(SAIDA))"
	./compilador_c/bin/mcc -Icompilador_c/inc "$(FONTE)" -o "$(SAIDA).asm"
	./simulador_completo/bin/montador compilador_c/rt/runtime.asm compilador_c/rt/biblioteca.asm "$(SAIDA).asm" -o "$(SAIDA).mob"

executar: trabalho
	$(MAKE) -C simulador_completo simulador
	./simulador_completo/bin/simulador "$(SAIDA).mob"

# atalhos para o T2
# make t2, make executar-t2
t2: bios_mancha
	$(MAKE) -C T2 all

executar-t2: t2
	$(MAKE) -C T2 executar

clean-t2:
	$(MAKE) -C T2 clean

# atalhos para o T3
# make t3, make executar-t3
t3: bios_mancha
	$(MAKE) -C T3 all

executar-t3: t3
	$(MAKE) -C T3 executar

clean-t3:
	$(MAKE) -C T3 clean