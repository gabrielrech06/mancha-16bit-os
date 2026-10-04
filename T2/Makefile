MCC = ../compilador_c/bin/mcc
MONTADOR = ../simulador_completo/bin/montador
BIOS = ../bios_mancha/src/bios.asm
SIMULADOR = ../simulador_completo/bin/simulador
FONTES = kernel.c programas.c tempo.c
ASSEMBLY = $(FONTES:.c=.asm)

all: t2.mob

$(MCC):
	$(MAKE) -C ../compilador_c bin/mcc

$(MONTADOR):
	$(MAKE) -C ../simulador_completo montador

%.asm: %.c syscalls.h tempo.h $(MCC)
	$(MCC) $< -o $@

t2.mob: $(BIOS) ponte.asm $(ASSEMBLY) $(MONTADOR)
	$(MONTADOR) $(BIOS) ponte.asm $(ASSEMBLY) -o t2.mob

executar: t2.mob
	$(MAKE) -C ../simulador_completo simulador
	$(SIMULADOR) t2.mob

clean:
	rm -f $(ASSEMBLY) t2.mob

.PHONY: all executar clean
