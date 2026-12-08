#!/usr/bin/env bash
# monta o teste com o catálogo e a configuração normais do T3.
set -euo pipefail

testes=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
t3=$(dirname -- "$testes")
raiz=$(dirname -- "$t3")
temporario=$(mktemp -d)
trap 'rm -rf -- "$temporario"' EXIT

base="$temporario/base"
mcc="$temporario/compilador_c/bin/mcc"
montador="$temporario/ferramentas/montador"
mob2bin="$temporario/ferramentas/mob2bin"
executor="$temporario/executor/bin/executa"

# compila as ferramentas originais e a imagem do SO deixando os binários no temporário.
mkdir -p "$temporario/compilador_c" "$temporario/executor"
cp -r -- "$raiz/compilador_c/src" "$raiz/compilador_c/Makefile" "$temporario/compilador_c/"
cp -- "$raiz/T2/testes/"{Makefile,executa.c} "$temporario/executor/"
make -C "$temporario/compilador_c" bin/mcc
make -C "$raiz/simulador_completo" BIN="$temporario/ferramentas" montador mob2bin
make -C "$temporario/executor" SIM_SRC="$raiz/simulador_completo/src"
make -C "$t3" BUILD="$base" MCC="$mcc" MONTADOR="$montador" "$base/t3.mob"

"$montador" "$testes/init.asm" "$t3/usuario/syscalls.asm" -o "$temporario/init.mob"
"$montador" "$testes/filho.asm" -o "$temporario/filho.mob"

# ambos usam só a primeira página de código. o init ainda ocupa dois setores no catálogo.
if ! awk '/^[TD] / && ("x" toupper($2) >= "x0200") { exit 1 }' \
    "$temporario/init.mob" "$temporario/filho.mob"; then
    echo 'Um dos programas excedeu a primeira página de código.' >&2
    exit 1
fi
"$mob2bin" "$temporario/init.mob" 1024 "$temporario/init.bin"
"$mob2bin" "$temporario/filho.mob" 512 "$temporario/filho.bin"
cat "$temporario/init.bin" "$temporario/filho.bin" > "$temporario/disco.img"

ip_salvo() {
    awk -v rotulo="$1" '
        $1 == "P" && $2 == rotulo { print $3; encontrou++ }
        END { if (encontrou != 1) exit 1 }
    ' "$2"
}
ip_init=$(ip_salvo apos_acesso_init "$temporario/init.mob")
ip_filho=$(ip_salvo apos_acesso_filho "$temporario/filho.mob")

# o executor reutiliza a CPU e os dispositivos do simulador, sem a interface interativa.
saida="$temporario/segfault.txt"
log="$temporario/segfault.log"
resumo="$temporario/resumo.md"
codigo=0
(cd "$temporario" && "$executor" base/t3.mob --disco disco.img --limite 1000000) \
    > "$saida" 2> "$log" || codigo=$?

validacao=0
if (( codigo != 0 )) || ! grep -Eq '^resultado=halt instrucoes=[1-9][0-9]* entradas_enviadas=0 entradas_previstas=0$' "$log"; then
    echo "O executor não confirmou o HALT (código $codigo)." >> "$log"
    validacao=1
elif ! awk -v ip_filho="$ip_filho" -v ip_init="$ip_init" -f "$testes/valida.awk" "$saida" \
    > "$resumo" 2>> "$log"; then
    validacao=1
fi
if (( validacao != 0 )); then
    printf '# Teste de exceção de memória\n\nFalhou. Consulte segfault.txt e segfault.log.\n' > "$resumo"
fi

mkdir -p "$t3/metricas3"
cp -- "$saida" "$log" "$resumo" "$t3/metricas3/"
cat "$resumo"
echo "Resultados em $t3/metricas3"
exit "$validacao"
