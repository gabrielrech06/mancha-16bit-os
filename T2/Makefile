MCC = ../compilador_c/bin/mcc
MONTADOR = ../simulador_completo/bin/montador
BIOS = ../bios_mancha/src/bios.asm
SIMULADOR = ../simulador_completo/bin/simulador

all: t2.mob

$(MCC):
	$(MAKE) -C ../compilador_c bin/mcc

$(MONTADOR):
	$(MAKE) -C ../simulador_completo montador

kernel.asm: kernel.c $(MCC)
	$(MCC) kernel.c -o kernel.asm

t2.mob: $(BIOS) ponte.asm kernel.asm $(MONTADOR)
	$(MONTADOR) $(BIOS) ponte.asm kernel.asm -o t2.mob

executar: t2.mob
	$(MAKE) -C ../simulador_completo simulador
	$(SIMULADOR) t2.mob

clean:
	rm -f kernel.asm t2.mob multitarefa_c.mob

.PHONY: all executar clean
