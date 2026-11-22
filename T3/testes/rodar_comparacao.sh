#!/usr/bin/env bash
# compara FIFO e LRU com a mesma carga
set -euo pipefail

testes=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
t3=$(dirname -- "$testes")
raiz=$(dirname -- "$t3")
mcc="$raiz/compilador_c/bin/mcc"
montador="$raiz/simulador_completo/bin/montador"
mob2bin="$raiz/simulador_completo/bin/mob2bin"
executor="$raiz/T2/testes/bin/executa"

temporario=$(mktemp -d)
trap 'rm -rf -- "$temporario"' EXIT
base="$temporario/base"
metricas="$temporario/metricas"
mkdir -p "$metricas"

make -C "$t3" BUILD="$base"
make -C "$raiz/T2/testes"

# monta a carga isolada, usando as mesmas rotinas de syscall da demo de usuário
paginas=5
"$mcc" -I"$t3/usuario" "$testes/carga.c" -o "$temporario/carga.asm" > /dev/null
"$montador" "$temporario/carga.asm" "$t3/usuario/syscalls.asm" "$testes/paginas.asm" \
    -o "$temporario/carga.mob" > /dev/null

# confere o início em 0 e a página de cada rótulo, assim uma alteração no código não muda o layout em silêncio
if ! awk '
    BEGIN {
        endereco["_f_init"] = "^0000$"
        endereco["fim_controle"] = "^0[01]"
        endereco["_f_pagina_a"] = endereco["fim_pagina_a"] = "^0[23]"
        endereco["_f_pagina_b"] = endereco["fim_pagina_b"] = "^0[45]"
        endereco["_f_pagina_c"] = endereco["fim_pagina_c"] = "^0[67]"
        endereco["_f_pagina_d"] = endereco["fim_pagina_d"] = "^0[89]"
    }
    $1 == "P" && ($2 in endereco) {
        if ($3 !~ endereco[$2]) erro = 1
        encontrados++
    }
    END { if (erro || encontrados != 10) exit 1 }
' "$temporario/carga.mob"; then
    echo 'A carga não ficou nas cinco páginas de código previstas.' >&2
    exit 1
fi

"$mob2bin" "$temporario/carga.mob" "$((paginas * 512))" "$temporario/carga.bin"
cat "$temporario/carga.bin" "$base/filho.bin" > "$temporario/disco-base.img"

# o catálogo da comparação usa a carga como init e mantém o filho no setor seguinte
awk -v paginas="$paginas" '
    $1 == "catalogo[PROGRAMA_INIT].paginas_codigo" && $2 == "=" { $3 = paginas ";"; init++ }
    $1 == "catalogo[PROGRAMA_FILHO].primeiro_setor" && $2 == "=" { $3 = paginas ";"; filho++ }
    { print }
    END { if (init != 1 || filho != 1) exit 1 }
' "$t3/memoria_processo.c" > "$temporario/memoria_processo.c"
"$mcc" -I"$t3" "$temporario/memoria_processo.c" -o "$temporario/memoria_processo.asm" > /dev/null

resumo="$metricas/resumo.md"
cat > "$resumo" <<'MD'
# Comparação FIFO vs LRU no T3

Mesma carga em todas as rodadas, com a sequência `A, B, A, C, A, D` repetida em [carga.c](../testes/carga.c).
O limite `0` usa todos os quadros disponíveis. O tempo está em instruções.

| Política | Limite | Quadros disponíveis | Faltas atendidas | Tempo total | Resultado |
|---|---:|---:|---:|---:|---|
MD

for politica in fifo lru; do
    minimo=0
    for limite in 0 8 6 5 4 3 2 1; do
        nome="${politica}_q${limite}"
        saida="$metricas/$nome.txt"
        log="$metricas/$nome.log"
        echo "Executando $nome"

        # muda só a política e o limite dessa rodada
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

        # cada rodada recebe uma cópia nova do disco, pois o simulador grava de volta ao sair
        cp "$temporario/disco-base.img" "$temporario/disco.img"
        codigo=0
        (cd "$temporario" && "$executor" t3.mob --disco disco.img) > "$saida" 2> "$log" || codigo=$?
        case "$codigo" in
            0)
                read -r quadros faltas tempo < <(awk -F '[ =]+' -v p="$politica" -v l="$limite" '
                    /^substituicao=/ {
                        if ($2 != p || $4 !~ /^[1-9][0-9]*$/ || (l > 0 && $4 != l)) erro = 1
                        quadros = $4
                    }
                    /^processos_criados=/ { faltas = $6 }
                    /^tempo_total=/ { tempo = $2 }
                    /FIM DAS METRICAS/ { fim = 1 }
                    END {
                        if (erro || !fim || quadros == "" || tempo == "" || faltas == "") exit 1
                        print quadros, faltas, tempo
                    }
                ' "$saida") || { echo "Métricas incompletas em $nome." >&2; exit 1; }

                # halt também pode ser consequência de uma exceção, o OK confirma o fim da carga
                if grep -Fxq 'OK' "$saida" && ! grep -Fq 'T3: excecao' "$saida"; then
                    resultado=concluiu
                    if (( limite > 0 && (minimo == 0 || limite < minimo) )); then minimo=$limite; fi
                else
                    resultado=sem_conclusao
                fi
                ;;
            2)
                quadros=-
                faltas=-
                tempo=-
                resultado=limite_de_passos
                ;;
            *)
                cat "$log" >&2
                exit "$codigo"
                ;;
        esac
        printf '| %s | %s | %s | %s | %s | %s |\n' \
            "$politica" "$limite" "$quadros" "$faltas" "$tempo" "$resultado" >> "$resumo"
    done
    printf '%s %s\n' "$politica" "$minimo" >> "$temporario/minimos.txt"
done

printf '\nMenor limite que concluiu entre os testados.\n\n' >> "$resumo"
while read -r politica minimo; do
    if (( minimo > 0 )); then
        printf -- '- %s com %s quadros.\n' "$politica" "$minimo" >> "$resumo"
    else
        printf -- '- %s sem conclusão com os limites positivos testados.\n' "$politica" >> "$resumo"
    fi
done < "$temporario/minimos.txt"

mkdir -p "$t3/metricas"
cp "$metricas/"* "$t3/metricas/"
echo "Resumo salvo em $t3/metricas/resumo.md"
