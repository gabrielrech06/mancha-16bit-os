MCC = ../compilador_c/bin/mcc
MONTADOR = ../simulador_completo/bin/montador
MOB2BIN = ../simulador_completo/bin/mob2bin
BIOS = ../bios_mancha/src/bios.asm
SIMULADOR = ../simulador_completo/bin/simulador
BUILD = build
ASM_KERNEL = $(addprefix $(BUILD)/,kernel.asm memoria_processo.asm quadros.asm disco.asm tempo.asm)
HEADERS_KERNEL = quadros.h disco.h memoria_processo.h programas.h ../T2/tempo.h
MODULOS_USUARIO = $(addprefix $(BUILD)/,init filho)
TAM_PROGRAMA = 512

# o init que cria dois filhos ocupa dois setores, o filho ainda ocupa um
$(BUILD)/init.bin: TAM_PROGRAMA = 1024

all: $(BUILD)/t3.mob $(BUILD)/disco.img

$(MCC):
	$(MAKE) -C ../compilador_c bin/mcc

$(MONTADOR):
	$(MAKE) -C ../simulador_completo montador

$(MOB2BIN):
	$(MAKE) -C ../simulador_completo mob2bin

$(BUILD):
	mkdir -p $@

$(BUILD)/%.asm: usuario/%.c usuario/syscalls.h programas.h $(MCC) | $(BUILD)
	$(MCC) -I. $< -o $@

$(BUILD)/tempo.asm: ../T2/tempo.c ../T2/tempo.h $(MCC) | $(BUILD)
	$(MCC) $< -o $@

$(BUILD)/%.asm: %.c $(HEADERS_KERNEL) $(MCC) | $(BUILD)
	$(MCC) -I../T2 $< -o $@

# monta cada programa separado, com a função inicial no endereço virtual 0.
$(BUILD)/%.mob: $(BUILD)/%.asm usuario/syscalls.asm $(MONTADOR)
	$(MONTADOR) $< usuario/syscalls.asm -o $@

# confere se o módulo cabe nos setores reservados antes de passar o tamanho ao mob2bin
$(BUILD)/%.bin: $(BUILD)/%.mob $(MOB2BIN) Makefile
	@limite=$$(printf '%04X' $(TAM_PROGRAMA)); \
	awk -v limite="$$limite" '/^[TD] / && ("x" toupper($$2) >= "x" limite) { exit 1 }' $< || \
		{ echo '$< excede os $(TAM_PROGRAMA) bytes reservados.' >&2; exit 1; }
	$(MOB2BIN) $< $(TAM_PROGRAMA) $@

# setores 0 e 1: init, setor 2: filho. o catálogo em memoria_processo.c segue essa ordem.
$(BUILD)/disco.img: $(addsuffix .bin,$(MODULOS_USUARIO))
	cat $^ > $@

# o rótulo do fim precisa vir depois dos módulos do kernel e dos seus dados
$(BUILD)/t3.mob: $(BIOS) ponte.asm $(ASM_KERNEL) fim_imagem.asm $(MONTADOR)
	$(MONTADOR) $(BIOS) ponte.asm $(ASM_KERNEL) fim_imagem.asm -o $@

# o simulador grava a imagem montada quando sai, então montamos uma cópia
executar: all
	$(MAKE) -C ../simulador_completo simulador
	cp $(BUILD)/disco.img $(BUILD)/disco-execucao.img
	$(SIMULADOR) $(BUILD)/t3.mob -D $(BUILD)/disco-execucao.img

comparar:
	bash testes/rodar_comparacao.sh

clean:
	rm -f $(addsuffix .asm,$(MODULOS_USUARIO)) $(addsuffix .mob,$(MODULOS_USUARIO)) \
	      $(addsuffix .bin,$(MODULOS_USUARIO)) $(ASM_KERNEL) $(BUILD)/t3.mob \
	      $(BUILD)/disco.img $(BUILD)/disco-execucao.img

.SECONDARY: $(addsuffix .asm,$(MODULOS_USUARIO)) $(addsuffix .mob,$(MODULOS_USUARIO))
.PHONY: all executar comparar clean
