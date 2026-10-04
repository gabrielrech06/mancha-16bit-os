#!/usr/bin/env bash
# roda as 12 combinações usando cópias temporárias das fontes do T2.
# as constantes dos arquivos originais e o t2.mob usado no simulador ficam preservados.
set -euo pipefail

testes=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
t2=$(dirname -- "$testes")
raiz=$(dirname -- "$t2")
metricas="$t2/metricas"

make -C "$raiz/simulador_completo" montador
make -C "$raiz/compilador_c" bin/mcc
make -C "$testes" all
mkdir -p "$metricas"

# o shell remove as cópias e os arquivos compilados quando terminar ou ocorrer erro.
temporario=$(mktemp -d)
trap 'rm -rf -- "$temporario"' EXIT
cp "$t2/tempo.c" "$t2/tempo.h" "$t2/syscalls.h" "$temporario/"

mcc="$raiz/compilador_c/bin/mcc"
montador="$raiz/simulador_completo/bin/montador"
"$mcc" "$temporario/tempo.c" -o "$temporario/tempo.asm" > /dev/null

for demo in cpu bloqueio; do
    demonstracao=DEMO_CPU
    entradas=()
    if [[ "$demo" == bloqueio ]]; then
        demonstracao=DEMO_BLOQUEIO
        entradas=(--entrada "$testes/entrada.txt")
    fi

    for politica in rr prioridade; do
        escalonador=ESCALONADOR_ROUND_ROBIN
        nome_politica=round-robin
        if [[ "$politica" == prioridade ]]; then
            escalonador=ESCALONADOR_PRIORIDADE
            nome_politica=prioridade
        fi

        for quantum in 2 4 8; do
            nome="${demo}_${politica}_q${quantum}"
            echo "Executando $nome"

            # troca somente os defines nas cópias. falha se algum define esperado sumiu.
            awk -v quantum="$quantum" -v escalonador="$escalonador" '
                $1 == "#define" && $2 == "QUANTUM" { $3 = quantum; q++ }
                $1 == "#define" && $2 == "ESCALONADOR" { $3 = escalonador; e++ }
                { print }
                END { if(q != 1 || e != 1) exit 1 }
            ' "$t2/kernel.c" > "$temporario/kernel.c"

            awk -v demonstracao="$demonstracao" '
                $1 == "#define" && $2 == "DEMONSTRACAO" { $3 = demonstracao; d++ }
                { print }
                END { if(d != 1) exit 1 }
            ' "$t2/programas.c" > "$temporario/programas.c"

            "$mcc" "$temporario/kernel.c" -o "$temporario/kernel.asm" > /dev/null
            "$mcc" "$temporario/programas.c" -o "$temporario/programas.asm" > /dev/null
            "$montador" "$raiz/bios_mancha/src/bios.asm" "$t2/ponte.asm" \
                "$temporario/kernel.asm" "$temporario/programas.asm" \
                "$temporario/tempo.asm" -o "$temporario/programa.mob" > /dev/null

            if ! "$testes/bin/executa" "$temporario/programa.mob" "${entradas[@]}" \
                --saida "$metricas/$nome.txt" 2> "$metricas/$nome.log"; then
                cat "$metricas/$nome.log" >&2
                exit 1
            fi

            # confirma a configuração apresentada pelo SO e a presença do resumo final.
            grep -Fq "escalonador=$nome_politica quantum=$quantum " "$metricas/$nome.txt"
            grep -Fq "FIM DAS METRICAS" "$metricas/$nome.txt"
        done
    done
done

echo "Concluídas as 12 execuções. Resultados em $metricas"
