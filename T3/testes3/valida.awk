# confere a ordem dos eventos, os PIDs e a diferença entre faltas atendidas e fatais.
BEGIN {
    FS = "[ =]+"
    esperado[1] = "T3: excecao 5 (pagina ausente) pid=2 ip salvo=0x" toupper(ip_filho)
    esperado[2] = "OK"
    esperado[3] = "T3: excecao 5 (pagina ausente) pid=1 ip salvo=0x" toupper(ip_init)
}

function exige(condicao, mensagem) {
    if (!condicao) {
        print mensagem > "/dev/stderr"
        erro = 1
    }
}

/^=+ METRICAS DO SO =+$/ {
    exige(!inicio && eventos == 3, "início das métricas fora da sequência esperada")
    inicio = 1
    next
}
!NF { next }
!inicio {
    exige($0 == esperado[++eventos], "evento inesperado: " $0)
    next
}
/^=+ FIM DAS METRICAS =+$/ { fim++; next }
fim || /^(T3:|!|OK$)/ { exige(0, "saída inesperada após início das métricas: " $0); next }
/^processos_criados=[0-9]+ preempcoes=[0-9]+ faltas_atendidas=[0-9]+$/ {
    totais++
    processos = $2; atendidas = $6
}
/^tempo_total=[0-9]+ tempo_ocioso=[0-9]+$/ { tempos++; tempo = $2 }
/^  vetor=[0-9]+ quantidade=[0-9]+$/ {
    exige(!($3 in vetor), "vetor repetido: " $3)
    vetor[$3] = $5
    if ($3 != 5 && $3 != 7 && $3 != 10) {
        exige($5 == 0, "interrupção inesperada no vetor " $3)
    }
}
/^PID=/ {
    pid = $2
    exige((pid == 1 || pid == 2) && $3 == "terminado" && !(pid in terminou),
          "registro inesperado: " $0)
    terminou[pid] = 1
}
pid && /^  criacao=[0-9]+ termino=[0-9]+ retorno=[0-9]+$/ { morte[pid] = $5 }
pid && /^  preempcoes=[0-9]+ faltas_atendidas=[0-9]+$/ { faltas[pid] = $5 }
pid == 1 && /^  bloqueado: entradas=[0-9]+ tempo=[0-9]+$/ { bloqueios = $4 }
pid == 1 && /^  executando: entradas=[0-9]+ tempo=[0-9]+$/ { execucoes = $4 }

END {
    exige(inicio && fim == 1, "métricas incompletas")
    exige(totais == 1 && processos == 2 && terminou[1] && terminou[2],
          "esperados dois processos terminados")
    exige(bloqueios == 1 && execucoes >= 2, "o init deve bloquear e voltar a executar")
    exige(tempos == 1 && (2 in morte) && morte[2] < morte[1] && morte[1] == tempo,
          "o filho deve morrer antes do init, cujo término fixa o tempo total")
    for (i = 0; i < 16; i++) {
        exige(i in vetor, "contador ausente para o vetor " i)
    }
    exige(vetor[7] == 5, "esperadas só as chamadas de criação, espera e três escritas")
    exige(faltas[1] == 1 && faltas[2] == 1 && atendidas == faltas[1] + faltas[2],
          "esperada uma falta de código atendida por processo")
    exige(vetor[5] - atendidas == 2, "esperadas duas faltas de dados fatais")
    if (erro) exit 1

    print "# Teste de exceção de memória\n"
    print "Ordem observada no console.\n"
    for (i = 1; i <= 3; i++) print "- " esperado[i]
    print "\n| Processos terminados | Vetor 1 | Vetor 5 | Faltas atendidas | Faltas fatais | Tempo total (instruções) | Encerramento |"
    print "|---:|---:|---:|---:|---:|---:|---|"
    printf "| %s | %s | %s | %s | %d | %s | HALT |\n", \
        processos, vetor[1], vetor[5], atendidas, vetor[5] - atendidas, tempo
}
