        .equ    SO_CRIA_PROC = 2          ; número escolhido para a chamada de criação (é o índice na tabela da BIOS)
        .equ    SO_MATA_PROC = 3          ; número escolhido para a chamada de morte

; a BIOS chama _kernel_inicio em modo supervisor, usando pilha_nucleo.
; aqui registramos as syscalls de criação/morte e montamos o quadro inicial do init.
_kernel_inicio:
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

        ; o C recebe o endereço do quadro temporário para copiar nele o contexto inicial do init.
        ld      r0, pilha_sistema         ; r0 = 0xF000, topo fixo da pilha usada nas interrupções
        add     r0, -32                   ; r0 = 0xEFE0, início das 16 palavras do quadro
        push    r0                        ; passa esse endereço como primeiro argumento do C
        call    _f_init_processos         ; C cria o init na tabela e copia seu quadro para 0xEFE0
        add     sp, 2                     ; retira o argumento de 2 bytes da pilha do núcleo

        ; rete lê a partir do sp real, então ele deve apontar para o quadro recém-preparado.
        ld      sp, pilha_sistema         ; sp = 0xF000, ainda antes das 16 palavras
        add     sp, -32                   ; sp = 0xEFE0, primeira palavra do quadro do init
        rete                              ; restaura os 16 registradores e começa o init em modo usuário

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
trata_mata_processo:
        ld      r2, sp                    ; r2 = posição do retorno do call feito pela BIOS
        add     r2, 2                     ; r2 = início do quadro temporário (pilha_sistema - 32)
        push    r2                        ; segundo argumento do C: ponteiro para o quadro
        push    r1                        ; primeiro argumento do C: PID para matar
        call    _f_so_mata_e_escalona     ; C devolve -1, 0, 1 ou 2 em r0
        add     sp, 4                     ; retira os dois argumentos e volta ao sp de entrada

        cmp     r0, 1                     ; retorno 1: o processo atual morreu e outro foi escolhido
        jmpc    eq, mata_troca            ; vai ao rete direto para preservar r0 do novo processo
        cmp     r0, 2                     ; retorno 2: nenhum processo ficou pronto
        jmpc    eq, mata_sem_pronto       ; nesse caso, na parte I, encerra a simulação
        ret                               ; retorno 0/-1: BIOS grava r0 no quadro do chamador e faz rete

mata_troca:
        ld      sp, pilha_sistema         ; sp = topo fixo da pilha de interrupção
        add     sp, -32                   ; sp = quadro do processo escolhido pelo escalonador
        rete                              ; restaura esse processo sem voltar ao despachante da BIOS

mata_sem_pronto:
        halt                              ; não tem processo pronto, na parte I termina a execução