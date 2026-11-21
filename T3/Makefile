MCC = ../compilador_c/bin/mcc
MONTADOR = ../simulador_completo/bin/montador
MOB2BIN = ../simulador_completo/bin/mob2bin
BUILD = build

all: $(BUILD)/disco.img

$(MCC):
	$(MAKE) -C ../compilador_c bin/mcc

$(MONTADOR):
	$(MAKE) -C ../simulador_completo montador

$(MOB2BIN):
	$(MAKE) -C ../simulador_completo mob2bin

$(BUILD):
	mkdir -p $@

$(BUILD)/init.asm: usuario/init.c $(MCC) | $(BUILD)
	$(MCC) $< -o $@

# monta o init primeiro, para que a função inicial fique no endereço virtual 0
$(BUILD)/init.mob: $(BUILD)/init.asm usuario/syscalls.asm $(MONTADOR)
	$(MONTADOR) $(BUILD)/init.asm usuario/syscalls.asm -o $@

# nesse teste inicial, a imagem tem só o init no setor 0 (512 bytes)
$(BUILD)/disco.img: $(BUILD)/init.mob $(MOB2BIN)
	@awk '/^[TD] / && $$2 !~ /^0[01][[:xdigit:]][[:xdigit:]]$$/ { exit 1 }' $< || { echo 'O init excede um setor de 512 bytes.' >&2; exit 1; }
	$(MOB2BIN) $< 512 $@

clean:
	rm -f $(BUILD)/init.asm $(BUILD)/init.mob $(BUILD)/disco.img

.PHONY: all clean