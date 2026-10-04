        .equ    SO_LE = 0                 ; número escolhido para a chamada de leitura
        .equ    SO_ESCREVE = 1            ; número escolhido para a chamada de escrita
        .equ    SO_CRIA_PROC = 2          ; número escolhido para a chamada de criação (é o índice na tabela da BIOS)
        .equ    SO_MATA_PROC = 3          ; número escolhido para a chamada de morte
        .equ    SO_ESPERA_PROC = 4        ; número escolhido para a chamada de espera
        .equ    INTERVALO_RELOGIO = 20000 ; instruções entre interrupções (comporta o atendimento com 16 desbloqueios e métricas)

; a BIOS chama _kernel_inicio em modo supervisor, usando pilha_nucleo.
; aqui registramos as syscalls e os handlers, montamos o quadro do init e ligamos console e relógio.
_kernel_inicio:
        ; tabela_syscalls[0] recebe o handler da chamada de leitura.
        ld      r0, SO_LE                 ; r0 = índice 0 da chamada de leitura
        add     r0, r0                    ; converte o índice em deslocamento em bytes
        add     r0, tabela_syscalls       ; r0 = endereço de tabela_syscalls[0]
        ld      r1, trata_le              ; r1 = endereço do handler de leitura
        st      r1, (r0)                  ; registra SO_LE na tabela da BIOS

        ; tabela_syscalls[1] recebe o handler da chamada de escrita.
        ld      r0, SO_ESCREVE            ; r0 = índice 1 da chamada de escrita
        add     r0, r0                    ; converte o índice em deslocamento em bytes
        add     r0, tabela_syscalls       ; r0 = endereço de tabela_syscalls[1]
        ld      r1, trata_escreve         ; r1 = endereço do handler de escrita
        st      r1, (r0)                  ; registra SO_ESCREVE na tabela da BIOS

        ; tabela_syscalls[2] recebe o endereço do handler da chamada de criação, cada entrada ocupa uma palavra (2 bytes).
        ld      r0, SO_CRIA_PROC          ; r0 = índice 2 da chamada que vamos registrar
        add     r0, r0                    ; r0 = deslocamento em bytes: índice * 2
        add     r0, tabela_syscalls       ; r0 = endereço de tabela_syscalls[2]
        ld      r1, trata_cria_processo   ; r1 = endereço do handler em assembly
        st      r1, (r0)                  ; grava esse endereço na entrada 2 da tabela

        ; tabela_syscalls[3] recebe o handler da chamada de morte.
        ld      r0, SO_MATA_PROC          ; r0 = índice 3 da chamada de morte
        add     r0, r0                    ; r0 = deslocamento em bytes: índice * 2
        add     r0, tabela_syscalls       ; r0 = endereço de tabela_syscalls[3]
        ld      r1, trata_mata_processo   ; r1 = endereço do handler de morte
        st      r1, (r0)                  ; grava esse endereço na entrada 3 da tabela

        ; tabela_syscalls[4] recebe o handler da chamada de espera.
        ld      r0, SO_ESPERA_PROC        ; r0 = índice 4 da chamada de espera
        add     r0, r0                    ; converte o índice em deslocamento em bytes
        add     r0, tabela_syscalls       ; r0 = endereço de tabela_syscalls[4]
        ld      r1, trata_espera_processo ; r1 = endereço do handler de espera
        st      r1, (r0)                  ; registra o handler na entrada 4 da tabela

        ; quadro 7 das syscalls: o ip fica em 7*8 = 0x38.
        ; contamos a entrada neste vetor e depois usamos o despacho normal da BIOS.
        ld      r0, trata_syscall         ; r0 = ponte comum a todas as chamadas de sistema
        st      r0, (0x38)                ; substitui só o ip do vetor 7, mantendo sp, cs e ds da BIOS

        ; quadro 8 do console: cada entrada do vetor ocupa 8 bytes, logo ip fica em 8*8 = 0x40.
        ld      r0, trata_console         ; r0 = endereço do handler da console do T2
        st      r0, (0x40)                ; substitui só o ip do quadro 8, mantém sp, cs e ds da BIOS

        ; a BIOS já atende a interrupção 10 e incrementa contador_tiques.
        ; depois ela salta para este gancho, com sp apontando para o quadro interrompido.
        ld      r0, trata_relogio         ; r0 = endereço da ponte que chama o tratamento do relógio em C
        st      r0, (retomada_escalonador) ; instala o gancho usado pelo handler de relógio da BIOS

        ; inicializa a contagem antes da criação do init, com o dispositivo parado e zerado.
        ld      r0, 0                     ; r0 = zero para parar e reiniciar o relógio
        outb    r0, (0x22)                ; zera o byte alto do limite do dispositivo
        outb    r0, (0x23)                ; limite zero desliga a contagem do relógio
        outb    r0, (0x20)                ; zera o byte alto do contador do relógio
        outb    r0, (0x21)                ; zera o byte baixo do contador do relógio
        call    _f_so_tempo_init          ; zera os intervalos acumulados e registra a duração de um intervalo

        ; o relógio também conta instruções da inicialização e dos handlers do SO.
        ; o intervalo deve permitir concluir os handlers antes de perder outro estouro.
        ld      r0, INTERVALO_RELOGIO      ; r0 = período do relógio, medido em instruções
        ld      r1, r0                    ; copia o período para separar seus dois bytes
        shr     r1, 8                     ; r1 = byte alto do período
        outb    r1, (0x22)                ; escreve o byte alto do limite do relógio
        outb    r0, (0x23)                ; escreve o byte baixo do limite. cada estouro gera a interrupção 10

        ; o C recebe o endereço do quadro temporário para copiar nele o contexto inicial do init.
        ld      r0, pilha_sistema         ; r0 = 0xF000, topo fixo da pilha usada nas interrupções
        add     r0, -32                   ; r0 = 0xEFE0, início das 16 palavras do quadro
        push    r0                        ; passa esse endereço como primeiro argumento do C
        call    _f_init_processos         ; C cria o init na tabela e copia seu quadro para 0xEFE0
        add     sp, 2                     ; retira o argumento de 2 bytes da pilha do núcleo

        ld      r0, 5                     ; máscara 00000101: console no bit 0 e relógio no bit 2
        outb    r0, (0x30)                ; habilita as duas fontes, rete restaura o init com interrupções permitidas
        jmp     retoma_processo           ; registra uma leitura do tempo e restaura o quadro inicial com rete

; interrupção 7: r0 contém o número da syscall e r1-r4 contêm seus argumentos.
; registra uma interrupção mesmo quando a BIOS não conhece o número solicitado.
; os valores originais devem chegar intactos ao despacho da BIOS.
trata_syscall:
        call    atualiza_tempo           ; consulta o relógio na entrada do vetor, preservando r0-r4
        push    r0                        ; guarda o número da syscall solicitado pelo processo
        push    r1                        ; guarda o primeiro argumento recebido
        push    r2                        ; guarda o segundo argumento recebido
        push    r3                        ; guarda o terceiro argumento recebido
        push    r4                        ; guarda o quarto argumento recebido
        ld      r0, 7                     ; r0 = vetor da interrupção, independente do número da syscall
        push    r0                        ; passa o número 7 como argumento da função em C
        call    _f_so_conta_interrupcao   ; incrementa interrupcoes[7] uma única vez para esta entrada
        add     sp, 2                     ; retira o argumento de dois bytes da pilha
        pop     r4                        ; recupera o quarto argumento, na ordem inversa dos push
        pop     r3                        ; recupera o terceiro argumento da syscall
        pop     r2                        ; recupera o segundo argumento da syscall
        pop     r1                        ; recupera o primeiro argumento da syscall
        pop     r0                        ; recupera o número da syscall para o despacho
        jmp     _bios_chamada_sistema     ; entrega o quadro original à BIOS, sem deixar um retorno extra na pilha

; int cria_processo(int end_inicio): função chamada pelo C de usuário.
; o mcc passa end_inicio pela pilha, a BIOS espera o número da syscall em r0 e o primeiro argumento em r1.
; essa função faz a tradução e executa trap 7.
_f_cria_processo:
        push    bp                        ; guarda o bp de quem chamou esta função
        ld      bp, sp                    ; fixa bp para acessar o argumento na pilha do C
        ld      r1, (bp+4)                ; r1 = end_inicio, primeiro argumento do C
        ld      r0, SO_CRIA_PROC          ; r0 = número 2, que identifica SO_CRIA_PROC
        trap    7                         ; CPU salva o contexto e entra no despachante da BIOS
        ld      sp, bp                    ; após o retorno do trap, desfaz a pilha dessa função
        pop     bp                        ; restaura o bp original do processo
        ret                               ; devolve ao C o PID que a BIOS colocou em r0

; a BIOS chama esse handler com end_inicio em r1.
; a função C do kernel recebe argumentos pela pilha e devolve o PID em r0.
; depois do ret, a BIOS grava esse r0 no quadro temporário antes de executar rete para voltar ao usuário.
trata_cria_processo:
        push    r1                        ; passa end_inicio como primeiro argumento do C
        call    _f_so_cria_processo       ; C reserva a entrada e devolve PID (ou -1) em r0
        add     sp, 2                     ; retira o argumento da pilha, mantém r0 intacto
        call    atualiza_tempo           ; atualiza a última leitura antes de voltar, preservando o PID retornado
        ret                               ; retorna ao despachante da BIOS, que vai finalizar com rete

; int mata_processo(int pid): função chamada pelo C de usuário.
; como na criação, traduzimos o argumento da pilha do C para r1 antes do trap.
_f_mata_processo:
        push    bp                        ; guarda o bp de quem chamou esta função
        ld      bp, sp                    ; fixa bp para acessar o argumento na pilha do C
        ld      r1, (bp+4)                ; r1 = PID do processo que deve morrer
        ld      r0, SO_MATA_PROC          ; r0 = número 3, que identifica SO_MATA_PROC
        trap    7                         ; CPU salva o contexto e entra no despachante da BIOS
        ld      sp, bp                    ; só executa se o processo chamador continuar vivo
        pop     bp                        ; restaura o bp original do processo
        ret                               ; devolve 0 ou -1 ao C pelo registrador r0

; a BIOS chega aqui por call, que deixou seu endereço de retorno em sp.
; O quadro de 16 palavras começa em sp+2, logo acima desse retorno.
; so_mata_e_escalona(pid, quadro_temp) recebe argumentos pela pilha do mcc.
; retorno 3 indica que o init morreu e as métricas finais já foram fixadas pelo C.
trata_mata_processo:
        ld      r2, sp                    ; r2 = posição do retorno do call feito pela BIOS
        add     r2, 2                     ; r2 = início do quadro temporário (pilha_sistema - 32)
        push    r2                        ; segundo argumento do C: ponteiro para o quadro
        push    r1                        ; primeiro argumento do C: PID para matar
        call    _f_so_mata_e_escalona     ; C devolve -1, 0, 1, 2 ou 3 em r0
        add     sp, 4                     ; retira os dois argumentos e volta ao sp de entrada

        cmp     r0, 3                     ; retorno 3: morreu o init, então o sistema deve encerrar
        jmpc    eq, fim_processos         ; vai ao encerramento, mesmo que ainda existam outros processos vivos
        cmp     r0, 1                     ; retorno 1: o processo atual morreu e outro foi escolhido
        jmpc    eq, retoma_processo       ; vai ao rete direto para preservar r0 do novo processo
        cmp     r0, 2                     ; retorno 2: nenhum processo ficou pronto
        jmpc    eq, sem_pronto            ; verifica se há processos vivos antes de decidir parar
        call    atualiza_tempo           ; consulta o tempo de saída, preservando o retorno 0 ou -1 da syscall
        ret                               ; retorno 0/-1: BIOS grava r0 no quadro do chamador e faz rete

; int espera_processo(int pid): função chamada pelo C de usuário.
; se a espera for válida, o retorno do trap fica suspenso até a morte do PID alvo.
_f_espera_processo:
        push    bp                        ; guarda o bp do chamador
        ld      bp, sp                    ; fixa bp para acessar o argumento do C
        ld      r1, (bp+4)                ; r1 = PID cuja morte o chamador quer esperar
        ld      r0, SO_ESPERA_PROC        ; r0 = número 4 da syscall de espera
        trap    7                         ; entra na BIOS, que chama o handler registrado
        ld      sp, bp                    ; executa quando o chamador retoma ou recebe erro imediato
        pop     bp                        ; restaura o bp original do chamador
        ret                               ; devolve 0 (alvo morreu) ou -1 (espera inválida) ao C

; a BIOS chama esse handler com PID em r1 e o retorno do call no topo da pilha.
; o C salva o quadro do chamador antes de bloqueá-lo e prepara o quadro do próximo.
trata_espera_processo:
        ld      r2, sp                    ; r2 = endereço do retorno do call da BIOS
        add     r2, 2                     ; r2 = início do quadro temporário, logo acima do retorno
        push    r2                        ; segundo argumento do C: quadro_temp
        push    r1                        ; primeiro argumento do C: PID esperado
        call    _f_so_espera_e_escalona   ; valida a espera, bloqueia o chamador e escolhe outro
        add     sp, 4                     ; retira os dois argumentos, preservando o resultado em r0
        cmp     r0, 1                     ; retorno 1: há um quadro pronto para restaurar
        jmpc    eq, retoma_processo       ; restaura o escolhido sem a BIOS sobrescrever seu r0
        cmp     r0, 2                     ; retorno 2: não existe processo PRONTO
        jmpc    eq, sem_pronto            ; entra no caminho de espera ociosa
        call    atualiza_tempo           ; consulta o relógio na saída, preservando o retorno de erro em r0
        ret                               ; retorno -1: BIOS devolve o erro ao mesmo chamador

; int le_caractere(): syscall de leitura usada pelo processo de usuário.
_f_le_caractere:
        push    bp                        ; guarda o bp do chamador
        ld      bp, sp                    ; fixa a pilha da função durante a syscall
        ld      r0, SO_LE                 ; r0 = número 0 da chamada de leitura
        trap    7                         ; entra no SO; sem entrada, o retorno fica suspenso
        ld      sp, bp                    ; executa quando a leitura terminou ou a chamada retornou erro
        pop     bp                        ; restaura o bp original do processo
        ret                               ; devolve ao C o caractere que o SO colocou no r0 salvo

; a BIOS chegou por call, então o quadro está 2 bytes acima do sp de entrada.
trata_le:
        ld      r1, sp                    ; r1 = endereço do retorno do call da BIOS
        add     r1, 2                     ; r1 = início do quadro temporário
        push    r1                        ; passa quadro_temp como único argumento ao C
        call    _f_so_le_e_escalona       ; salva o contexto, lê ou bloqueia, e escolhe quem executa
        add     sp, 2                     ; retira o argumento do C, mantendo o código de controle em r0
        cmp     r0, 1                     ; retorno 1: o quadro do atual ou de outro já está preparado
        jmpc    eq, retoma_processo       ; restaura o quadro diretamente, preservando o caractere em r0
        cmp     r0, 2                     ; retorno 2: todos os processos vivos estão bloqueados
        jmpc    eq, sem_pronto            ; entra no estado ocioso até algum evento desbloquear um processo
        call    atualiza_tempo           ; atualiza a última leitura, preservando o retorno de erro em r0
        ret                               ; retorno -1: a BIOS devolve o erro ao chamador

; int escreve_caractere(int c): syscall de escrita usada pelo processo de usuário.
; traduz o argumento da pilha do C para r1, como nas chamadas de criação e morte.
_f_escreve_caractere:
        push    bp                        ; guarda o bp do chamador
        ld      bp, sp                    ; fixa bp para acessar o argumento empilhado pelo C
        ld      r1, (bp+4)                ; r1 = caractere que o processo quer escrever
        ld      r0, SO_ESCREVE            ; r0 = número 1 da chamada de escrita
        trap    7                         ; entra no SO. se a saída não estiver pronta, o chamador bloqueia
        ld      sp, bp                    ; executa quando a escrita terminou ou a chamada retornou erro
        pop     bp                        ; restaura o bp original do processo
        ret                               ; devolve 0 (sucesso) ou -1 (erro) ao C em r0

; a BIOS chama por call, quadro_temp começa em sp+2 e o caractere está em r1.
trata_escreve:
        ld      r2, sp                    ; r2 = endereço do retorno do call da BIOS
        add     r2, 2                     ; r2 = início do quadro temporário do chamador
        push    r2                        ; segundo argumento do C: quadro_temp
        push    r1                        ; primeiro argumento do C: caractere a escrever
        call    _f_so_escreve_e_escalona  ; salva o contexto, escreve ou bloqueia, e prepara quem executa
        add     sp, 4                     ; retira os dois argumentos, preservando o código de controle em r0
        cmp     r0, 1                     ; retorno 1: há um quadro preparado, inclusive se for do mesmo processo
        jmpc    eq, retoma_processo       ; restaura o quadro com o retorno 0 da escrita, sem a BIOS sobrescrevê-lo
        cmp     r0, 2                     ; retorno 2: nenhum processo ficou PRONTO
        jmpc    eq, sem_pronto            ; entra no estado ocioso enquanto houver processos bloqueados
        call    atualiza_tempo           ; consulta o relógio antes de devolver um erro, preservando r0
        ret                               ; retorno -1: BIOS devolve o erro ao chamador

; interrupção 8: entra diretamente pelo vetor, com sp já no início do quadro.
; a coleta na BIOS retorna por ret, permitindo ao kernel completar a E/S pendente.
trata_console:
        call    atualiza_tempo           ; consulta o relógio antes da coleta de caracteres e do tratamento em C
        call    bios_console_atualiza     ; transfere os caracteres da porta para o buffer da BIOS
        ld      r0, sp                    ; r0 = início do quadro interrompido, após a coleta retornar
        push    r0                        ; passa quadro_temp ao tratamento da console em C
        call    _f_so_console_e_escalona  ; salva o interrompido, trata pendências de E/S e prepara um quadro
        add     sp, 2                     ; retira o argumento, preservando o resultado em r0
        cmp     r0, 1                     ; verifica se há processo pronto para retomar
        jmpc    eq, retoma_processo       ; restaura o escolhido. pode ser um leitor que acordou do ocioso
        jmp     sem_pronto                ; sem processo pronto, volta ao estado ocioso

; interrupção 10: a BIOS chega aqui por jmp, depois de incrementar contador_tiques.
; como não existe retorno de call no topo, sp já aponta para o início do quadro temporário.
trata_relogio:
        call    _f_so_tempo_tique         ; contabiliza este intervalo uma vez, antes das consultas de tempo do handler
        ld      r0, sp                    ; r0 = endereço do quadro do processo interrompido ou da execução ociosa
        push    r0                        ; passa quadro_temp como único argumento da função C
        call    _f_so_relogio_e_escalona   ; salva o contexto, desconta quantum, trata pendências e prepara quem executa
        add     sp, 2                     ; retira o argumento da pilha e mantém o resultado em r0
        cmp     r0, 1                     ; retorno 1: existe um quadro preparado para retomar
        jmpc    eq, retoma_processo       ; restaura o processo escolhido, que pode ser o próprio interrompido
        jmp     sem_pronto                ; retorno 2: verifica se deve ficar ocioso ou encerrar

; caminho comum quando um handler já preparou o quadro do processo escolhido.
retoma_processo:
        call    atualiza_tempo           ; registra a última leitura antes de devolver a CPU ao processo escolhido
        ld      sp, pilha_sistema         ; sp = topo fixo da pilha de interrupção
        add     sp, -32                   ; sp = quadro do processo escolhido pelo escalonador
        rete                              ; restaura esse processo sem voltar ao despachante da BIOS

; sem processo PRONTO, o quadro temporário já não deve ser restaurado ao chamador.
; abandona a pilha do handler e usa a pilha do núcleo para a execução ociosa.
sem_pronto:
        ld      sp, pilha_nucleo          ; descarta a cadeia de chamadas da syscall que bloqueou/terminou
        call    _f_so_tem_processos_vivos ; r0 = 1 se há processos vivos, mesmo que bloqueados
        call    atualiza_tempo           ; atualiza o relógio antes de ficar ocioso ou parar, preservando r0
        cmp     r0, 0                     ; verifica se a tabela ficou sem processos vivos
        jmpc    eq, fim_processos         ; todos morreram: pode encerrar a simulação
        ei                                ; mantém a CPU capaz de atender interrupções externas
so_ocioso:
        jmp     so_ocioso                 ; aguarda interrupções de console ou relógio, que podem desbloquear processos
fim_processos:
        di                                ; mantém interrupções externas desabilitadas durante o encerramento
        ld      r0, 0                     ; r0 = zero para desligar o relógio e suas fontes de interrupção
        outb    r0, (0x22)                ; zera o byte alto do limite do relógio
        outb    r0, (0x23)                ; limite zero para a contagem do dispositivo
        outb    r0, (0x30)                ; desabilita as fontes externas no controlador de interrupções
        ld      sp, pilha_nucleo          ; descarta a cadeia de chamadas e usa a pilha do núcleo para imprimir
        ld      bp, sp                    ; começa uma nova cadeia de chamadas em C, sem voltar ao processo morto
        call    _f_so_metricas_imprime    ; apresenta os dados já fixados, com o relógio parado
        halt                              ; encerra após a morte do init, ou quando não há processos vivos

; consulta o tempo em um Tempo temporário de duas palavras, mantendo r0-r4 do chamador.
; as consultas de entrada e saída ajudam a reconhecer o reinício do contador entre atendimentos.
; o C pode alterar r0-r4. bp é preservado pela convenção do mcc.
atualiza_tempo:
        push    r0                        ; guarda o retorno da syscall ou outro valor usado pelo chamador
        push    r1                        ; guarda o primeiro argumento da syscall, quando houver
        push    r2                        ; preserva também r2, que pode conter um endereço temporário
        push    r3                        ; preserva r3, pois as chamadas em C podem usá-lo
        push    r4                        ; preserva r4 pelo mesmo motivo
        sub     sp, 4                     ; reserva quatro bytes para um struct Tempo local: alto e baixo
        ld      r0, sp                    ; r0 = endereço do Tempo temporário reservado na pilha
        push    r0                        ; passa esse endereço como argumento de so_tempo_agora
        call    _f_so_tempo_agora         ; consulta o tempo e atualiza ultimo_contador e virada_antecipada
        add     sp, 6                     ; retira o argumento de dois bytes e o Tempo temporário de quatro bytes
        pop     r4                        ; restaura r4 na ordem inversa dos push
        pop     r3                        ; restaura r3 do chamador
        pop     r2                        ; restaura r2 do chamador
        pop     r1                        ; restaura o argumento original da syscall
        pop     r0                        ; restaura o resultado original, sem devolver o tempo como retorno da syscall
        ret                               ; retorna com sp e todos os registradores gerais preservados

; int relogio_intervalo(): devolve ao C o mesmo período usado na configuração do dispositivo.
; assim o kernel não precisa repetir o valor de INTERVALO_RELOGIO em um define de C.
_f_relogio_intervalo:
        ld      r0, INTERVALO_RELOGIO      ; r0 = quantidade de instruções de um intervalo do relógio
        ret                               ; devolve o intervalo ao C pelo registrador de retorno

; int relogio_contador(): lê as instruções decorridas dentro do intervalo atual.
; o contador continua avançando enquanto o SO executa e volta a zero a cada intervalo.
; lemos alto, baixo e alto novamente: se o alto mudou, repetimos a leitura.
; com o intervalo atual de 20000, a leitura é curta o suficiente para detectar também o reinício.
; essas funções são chamadas pelo kernel em modo supervisor, com interrupções desabilitadas.
_f_relogio_contador:
relogio_leitura_repete:
        ld      r0, 0                     ; zera o registrador: inb altera só seus oito bits menos significativos
        ld      r1, 0                     ; elimina qualquer byte alto deixado pelo chamador em r1
        ld      r2, 0                     ; elimina qualquer byte alto deixado pelo chamador em r2
        inb     r0, (0x20)                ; r0 = primeira leitura do byte alto do contador
        inb     r1, (0x21)                ; r1 = byte baixo, que corresponde ao instante medido
        inb     r2, (0x20)                ; r2 = nova leitura do byte alto, para conferir a consistência
        cmp     r0, r2                    ; verifica se o byte alto mudou entre as duas leituras
        jmpc    ne, relogio_leitura_repete ; se mudou, descarta os bytes e faz uma nova tentativa
        shl     r0, 8                     ; desloca o byte alto para os bits 8 a 15
        or      r0, r1                    ; junta os dois bytes em uma única palavra de 16 bits
        ret                               ; devolve o contador. isso ainda não é o tempo total do SO.

; acesso ao console usado pelo C do kernel, em modo supervisor.
; a leitura usa o buffer preenchido pela interrupção 8 da BIOS.
; essas funções são chamadas dentro do SO, as syscalls do usuário usarão trap 7.

; int console_tem_entrada(): consulta o buffer, sem consumir caracteres.
_f_console_tem_entrada:
        call    bios_console_disponivel   ; BIOS devolve em r0 a quantidade de caracteres no buffer
        ret                               ; retorna essa quantidade ao C do kernel

; int console_le(): retira exatamente um caractere do buffer da BIOS.
; o C precisa verificar console_tem_entrada antes de chamar esta função.
_f_console_le:
        call    bios_console_le           ; BIOS retira um caractere e devolve seu código em r0
        ret                               ; devolve ao C um valor de 0 a 255

; int console_pode_escrever(): consulta o bit de saída pronta na porta de estado.
_f_console_pode_escrever:
        inb     r0, (2)                   ; lê o estado do console na porta 0x0002
        and     r0, 1                     ; mantém só o bit 0, que indica saída pronta
        ret                               ; devolve 0 ou 1 ao C. (no simulador a saída sempre ta pronta)

; void console_escreve(int c): traduz o argumento do C para a convenção da BIOS.
_f_console_escreve:
        push    bp                        ; preserva o bp do chamador
        ld      bp, sp                    ; fixa bp para acessar o argumento empilhado pelo C
        ld      r0, (bp+4)                ; r0 = caractere que o kernel quer escrever
        call    bios_putc                 ; BIOS escreve o byte menos significativo na porta de dados
        ld      sp, bp                    ; volta ao topo da pilha desta função
        pop     bp                        ; restaura o bp original do chamador
        ret                               ; retorna ao C do kernel depois da escrita

; void console_imprime(char *texto): escreve uma string terminada em zero, em modo supervisor.
_f_console_imprime:
        push    bp                        ; preserva o bp usado pela função C chamadora
        ld      bp, sp                    ; fixa a base para localizar o argumento na pilha do mcc
        ld      r0, (bp+4)                ; r0 = endereço da string fornecida pelo C
        call    bios_imprime              ; a BIOS escreve os caracteres até encontrar o terminador zero
        ld      sp, bp                    ; recupera o topo da pilha desta função
        pop     bp                        ; restaura o bp da função C chamadora
        ret                               ; volta ao C após a escrita da string

; void console_imprime_int(int valor): escreve um inteiro decimal com a rotina da BIOS.
_f_console_imprime_int:
        push    bp                        ; preserva o bp da função C chamadora
        ld      bp, sp                    ; fixa a base para acessar o argumento empilhado pelo mcc
        ld      r0, (bp+4)                ; r0 = inteiro que será apresentado em decimal
        call    bios_imprime_dec          ; a BIOS converte o inteiro para dígitos e escreve no console
        ld      sp, bp                    ; recupera o topo da pilha desta função
        pop     bp                        ; restaura o bp original da função C chamadora
        ret                               ; volta ao C depois da impressão do inteiro
