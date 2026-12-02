# valida cada rodada e escreve uma linha da tabela. detalhes de falha vão para o log.
BEGIN {
    FS = "[ =]+"
    split("1234 2345 3456 4567 5678", marcas_esperadas)
    split(marcas, marcas_lidas)
    split("escalonador substituicao totais tempos", campos_globais)
    split("duracao contadores pronto bloqueado executando resposta", campos_pid)
}

function exige(condicao, mensagem) {
    if (!condicao) {
        print nome ": " mensagem > "/dev/stderr"
        erro = 1
    }
}

function registra(campo, dono) {
    exige(++visto[dono, campo] == 1, "campo repetido " campo " em " dono)
}

function valor(numero) {
    return numero == "" ? "-" : numero
}

/^[A-E] OK$/ && !iniciou {
    concluidos++
    exige(substr("ABCDE", concluidos, 1) == $1, "marcador ausente, repetido ou fora de ordem: " $0)
    next
}
/^=+ METRICAS DO SO =+$/ {
    exige(!iniciou, "início das métricas repetido")
    iniciou = 1
    next
}
/^=+ FIM DAS METRICAS =+$/ {
    exige(iniciou && !fechou, "fim das métricas fora de ordem")
    fechou = 1
    next
}
!NF { next }
!iniciou || fechou || /^(T3:|!)/ {
    exige(0, "saída inesperada: " $0)
    next
}

/^escalonador=(prioridade|round-robin) quantum=[0-9]+ intervalo=[0-9]+$/ {
    registra("escalonador", "SO"); next
}
/^substituicao=(fifo|lru) quadros_usuario=[0-9]+$/ {
    registra("substituicao", "SO")
    politica_lida = $2; quadros = $4; next
}
/^processos_criados=[0-9]+ preempcoes=[0-9]+ faltas_atendidas=[0-9]+$/ {
    registra("totais", "SO")
    processos = $2; preempcoes_total = $4; faltas_total = $6; next
}
/^tempo_total=[0-9]+ tempo_ocioso=[0-9]+$/ {
    registra("tempos", "SO")
    tempo = $2; tempo_ocioso = $4; next
}
/^  vetor=[0-9]+ quantidade=[0-9]+$/ {
    vetor = $3 + 0
    exige(vetor < 16 && !(vetor in interrupcoes), "vetor inválido ou repetido: " vetor)
    interrupcoes[vetor] = $5
    if (vetor != 5 && (vetor < 7 || vetor > 10)) {
        exige($5 == 0, "interrupção inesperada no vetor " vetor)
    }
    next
}
/^PID=[1-6] terminado$/ {
    pid = $2
    exige(!(pid in terminou), "registro repetido do PID " pid)
    terminou[pid] = 1
    next
}
pid && /^  criacao=[0-9]+ termino=[0-9]+ retorno=[0-9]+$/ {
    registra("duracao", pid)
    termino[pid] = $5
    exige($5 - $3 == $7, "tempo de retorno inconsistente no PID " pid)
    next
}
pid && /^  preempcoes=[0-9]+ faltas_atendidas=[0-9]+$/ {
    registra("contadores", pid)
    preempcoes[pid] = $3; faltas[pid] = $5; next
}
pid && /^  (pronto|bloqueado|executando): entradas=[0-9]+ tempo=[0-9]+$/ {
    estado = substr($2, 1, length($2) - 1)
    registra(estado, pid)
    if (estado == "executando") execucoes[pid] = $4
    next
}
pid && /^  resposta_media=([0-9]+|- \(sem amostras\)) amostras=[0-9]+$/ {
    registra("resposta", pid); next
}
/^(tempos em instrucoes; media de resposta truncada|interrupcoes por vetor:|historico dos processos:)$/ { next }
{ exige(0, "linha de métricas inesperada ou incompleta: " $0) }

END {
    exige(codigo == 0, "executor encerrou com código " codigo)
    exige(concluidos == 5, "esperados os cinco marcadores de A a E")
    exige(iniciou && fechou, "métricas ausentes ou incompletas")
    for (i in campos_globais) {
        exige(visto["SO", campos_globais[i]] == 1, "campo global obrigatório: " campos_globais[i])
    }
    for (i = 0; i < 16; i++) {
        exige(i in interrupcoes, "contador ausente para o vetor " i)
    }
    exige(politica_lida == politica && quadros > 0 && (limite == 0 || quadros == limite),
          "configuração lida diverge da solicitada")
    exige(processos == 6, "esperados seis processos criados")
    for (i = 1; i <= 6; i++) {
        exige(i in terminou, "registro de término ausente para o PID " i)
        for (j in campos_pid) {
            exige(visto[i, campos_pid[j]] == 1, "campo obrigatório no PID " i ": " campos_pid[j])
        }
        soma_preempcoes += preempcoes[i]
        soma_faltas += faltas[i]
    }
    for (i = 2; i <= 6; i++) {
        exige(preempcoes[i] > 0 && execucoes[i] > 1, "sem preempção e retomada do PID " i)
        exige(faltas[i] > 0, "sem falta de página atendida para o PID " i)

        marca = marcas_lidas[i - 1]
        esperada = marcas_esperadas[i - 1]
        if (limite == 0) { valida = marca == "0000" }
        else if (limite == 16) { valida = marca == "0000" || marca == esperada }
        else { valida = marca == esperada }
        exige(valida && marca ~ /^[0-9a-f][0-9a-f][0-9a-f][0-9a-f]$/,
              "marca de swap inválida no PID " i ": " valor(marca))
        separador = i == 2 ? "" : " / "
        lista_preempcoes = lista_preempcoes separador valor(preempcoes[i])
        lista_faltas = lista_faltas separador valor(faltas[i])
    }
    exige(faltas_total == soma_faltas && faltas_total == interrupcoes[5],
          "contagem de faltas inconsistente com os PIDs ou com o vetor 5")
    exige(preempcoes_total == soma_preempcoes, "contagem de preempções inconsistente com os PIDs")
    exige(tempo > 0 && tempo_ocioso <= tempo && tempo == termino[1], "tempo global inconsistente")

    printf "| %s | %s | %s | %s | %s | %s | %s | %s |\n", \
        politica, limite, valor(quadros), lista_preempcoes, lista_faltas, \
        valor(faltas_total), valor(tempo), erro ? "falhou" : "concluiu"
    exit erro
}
