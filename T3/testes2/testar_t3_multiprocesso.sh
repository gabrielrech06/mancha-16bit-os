#!/usr/bin/env bash
# roda a mesma carga com FIFO e LRU
set -euo pipefail

if [[ $# -gt 1 || ( $# -eq 1 && $1 != --demo && $1 != --help ) ]]; then
    printf 'Uso: %s [--demo]\n' "$0" >&2
    exit 2
fi
if [[ ${1:-} == --help ]]; then
    printf 'Uso: %s [--demo]\n' "$0"
    echo 'Sem opção: executa as seis configurações e salva os resultados.'
    echo '--demo: abre o simulador interativo com LRU e todos os quadros.'
    exit 0
fi

testes=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
t3=$(dirname -- "$testes")
raiz=$(dirname -- "$t3")
temporario=$(mktemp -d)
trap 'rm -rf -- "$temporario"' EXIT

mkdir -p "$temporario/compilador_c"
base="$temporario/base"
metricas="$temporario/metricas"
mcc="$temporario/compilador_c/bin/mcc"
montador="$temporario/ferramentas/montador"
mob2bin="$temporario/ferramentas/mob2bin"
executor="$temporario/executor/bin/executa"

# reaproveita os Makefiles e mantém todos os binários intermediários fora do repositório.
cp -r -- "$raiz/compilador_c/src" "$raiz/compilador_c/Makefile" "$temporario/compilador_c/"
make -C "$temporario/compilador_c" bin/mcc
make -C "$raiz/simulador_completo" BIN="$temporario/ferramentas" montador mob2bin
make -C "$t3" BUILD="$base" MCC="$mcc" "$base/kernel.asm" "$base/disco.asm" "$base/tempo.asm"

"$mcc" -I"$t3" -I"$t3/usuario" "$testes/init.c" -o "$temporario/init.asm"
"$montador" "$temporario/init.asm" "$t3/usuario/syscalls.asm" -o "$temporario/init.mob"
if ! awk '/^[TD] / && ("x" toupper($2) >= "x0400") { exit 1 }' "$temporario/init.mob"; then
    echo 'O init excedeu os dois setores reservados.' >&2
    exit 1
fi
"$mob2bin" "$temporario/init.mob" 1024 "$temporario/init.bin"

# a carga original fornece as quatro rotinas de cálculo. muda só o símbolo de entrada exportado.
sed 's/_f_init,/_f_filho,/' "$t3/testes/paginas.asm" > "$temporario/paginas.asm"
"$montador" "$testes/filho.asm" "$t3/usuario/syscalls.asm" "$temporario/paginas.asm" -o "$temporario/filho.mob"
if ! awk '
    BEGIN {
        pagina["_f_filho"] = "^0000$"
        pagina["fim_controle"] = "^0[01]"
        pagina["_f_pagina_a"] = pagina["fim_pagina_a"] = "^0[23]"
        pagina["_f_pagina_b"] = pagina["fim_pagina_b"] = "^0[45]"
        pagina["_f_pagina_c"] = pagina["fim_pagina_c"] = "^0[67]"
        pagina["_f_pagina_d"] = pagina["fim_pagina_d"] = "^0[89]"
    }
    $1 == "P" && ($2 in pagina) {
        if ($3 !~ pagina[$2]) erro = 1
        encontrados++
    }
    END { if (erro || encontrados != 10) exit 1 }
' "$temporario/filho.mob"; then
    echo 'O filho não ficou nas cinco páginas de código previstas.' >&2
    exit 1
fi
"$mob2bin" "$temporario/filho.mob" 2560 "$temporario/filho.bin"
cat "$temporario/init.bin" "$temporario/filho.bin" > "$temporario/disco-base.img"

# os setores iniciais continuam iguais. só a quantidade de páginas do filho muda.
awk '
    $1 == "catalogo[PROGRAMA_FILHO].paginas_codigo" && $2 == "=" { $3 = "5;"; alterado++ }
    { print }
    END { if (alterado != 1) exit 1 }
' "$t3/memoria_processo.c" > "$temporario/memoria_processo.c"
"$mcc" -I"$t3" "$temporario/memoria_processo.c" -o "$temporario/memoria_processo.asm"

monta_rodada() {
    local politica=$1 limite=$2
    awk -v politica="SUBSTITUICAO_${politica^^}" -v limite="$limite" '
        $1 == "#define" && $2 == "POLITICA_SUBSTITUICAO" { $3 = politica; p++ }
        $1 == "#define" && $2 == "LIMITE_QUADROS_USUARIO" { $3 = limite; q++ }
        { print }
        END { if (p != 1 || q != 1) exit 1 }
    ' "$t3/quadros.c" > "$temporario/quadros.c"
    "$mcc" -I"$t3" "$temporario/quadros.c" -o "$temporario/quadros.asm" > /dev/null
    "$montador" "$raiz/bios_mancha/src/bios.asm" "$t3/ponte.asm" "$base/kernel.asm" \
        "$temporario/memoria_processo.asm" "$temporario/quadros.asm" "$base/disco.asm" \
        "$base/tempo.asm" "$t3/fim_imagem.asm" -o "$temporario/t3.mob" > /dev/null

    # o simulador grava de volta no disco. cada rodada parte da mesma imagem.
    cp -- "$temporario/disco-base.img" "$temporario/disco.img"
}

executa_rodada() (
    cd "$temporario"
    "$executor" t3.mob --disco disco.img --entrada entrada.txt --limite 15000000
)

if [[ ${1:-} == --demo ]]; then
    make -C "$raiz/simulador_completo" BIN="$temporario/ferramentas" simulador
    monta_rodada lru 0
    "$temporario/ferramentas/simulador" "$temporario/t3.mob" -D "$temporario/disco.img"
    exit 0
fi

mkdir -p "$temporario/executor"
cp -- "$raiz/T2/testes/"{Makefile,executa.c} "$temporario/executor/"
make -C "$temporario/executor" SIM_SRC="$raiz/simulador_completo/src"
cp -- "$testes/entrada.txt" "$temporario/entrada.txt"

# a troca fica na face 1, trilha 0. os PIDs 2 a 6 ocupam as posições 1 a 5.
# cada marca foi empilhada em bp-6, no deslocamento 506 da página de dados.
le_marca_troca() {
    local setor=$1
    local endereco=$(((40 * 18 + setor) * 512 + 506))
    od -An -tx1 -j "$endereco" -N 2 "$temporario/disco.img" | tr -d '[:space:]'
}

mkdir -p "$metricas"
resumo="$metricas/resumo.md"
cat > "$resumo" <<'MD'
# Comparação FIFO vs LRU com cinco filhos

O limite `0` usa todos os quadros disponíveis. O tempo está em instruções.
Os valores por filho seguem a ordem de A a E (PIDs 2 a 6). O total de faltas inclui o init.

| Política | Limite | Quadros | Preempções A–E | Faltas A–E | Faltas totais | Tempo total | Resultado |
|---|---:|---:|---|---|---:|---:|---|
MD

falhas=0
for limite in 0 16 3; do
    for politica in fifo lru; do
        nome="${politica}_q${limite}"
        echo "Executando $nome"
        monta_rodada "$politica" "$limite"
        saida="$metricas/$nome.txt"
        log="$metricas/$nome.log"
        codigo=0
        executa_rodada > "$saida" 2> "$log" || codigo=$?

        marcas=()
        for pid in 2 3 4 5 6; do
            marca=ausente
            if (( codigo == 0 )); then
                marca=$(le_marca_troca "$((pid - 1))" 2>> "$log") || marca=erro
            fi
            marcas+=("$marca")
            printf 'troca_pid%s=%s\n' "$pid" "$marca" >> "$log"
        done

        if ! awk -v nome="$nome" -v politica="$politica" -v limite="$limite" -v codigo="$codigo" \
            -v marcas="${marcas[*]}" \
            -f "$testes/valida.awk" "$saida" >> "$resumo" 2>> "$log"; then
            falhas=$((falhas + 1))
            echo "Falhou: $nome"
        fi
    done
done

mkdir -p "$t3/metricas2"
cp -- "$metricas/"* "$t3/metricas2/"
cat "$resumo"
echo "Resultados em $t3/metricas2"
if (( falhas > 0 )); then exit 1; fi
