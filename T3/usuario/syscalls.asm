; essas rotinas fazem parte do módulo de usuário, com os números seguindo a lógica do T2
        .equ    SO_LE = 0                ; chamada de leitura no console
        .equ    SO_ESCREVE = 1           ; chamada de escrita no console
        .equ    SO_CRIA_PROC = 2         ; chamada para criar um processo a partir do catálogo
        .equ    SO_MATA_PROC = 3         ; chamada para encerrar um processo
        .equ    SO_ESPERA_PROC = 4       ; chamada para esperar a morte de um processo

; int le_caractere()
_f_le_caractere:
        push    bp                        ; guarda o bp do chamador
        ld      bp, sp                    ; fixa a base da ponte
        ld      r0, SO_LE                 ; número da chamada de sistema
        trap    7                         ; entra no SO e pode bloquear até chegar uma entrada
        ld      sp, bp                    ; volta ao topo da pilha desta função
        pop     bp                        ; recupera o bp do chamador
        ret                               ; devolve o caractere em r0

; int escreve_caractere(int c)
_f_escreve_caractere:
        push    bp                        ; guarda o bp do chamador
        ld      bp, sp                    ; fixa a base para acessar o argumento
        ld      r1, (bp+4)                ; primeiro argumento do C: caractere
        ld      r0, SO_ESCREVE            ; número da chamada de sistema
        trap    7                         ; entra no SO, o retorno vem em r0
        ld      sp, bp                    ; volta ao topo da pilha desta função
        pop     bp                        ; recupera o bp do chamador
        ret                               ; volta ao C com o resultado em r0

; int cria_processo(int id_programa)
_f_cria_processo:
        push    bp                        ; guarda o bp do chamador
        ld      bp, sp                    ; fixa a base para acessar o argumento
        ld      r1, (bp+4)                ; primeiro argumento do C: ID do catálogo de programas
        ld      r0, SO_CRIA_PROC          ; número da chamada de sistema
        trap    7                         ; o kernel prepara o novo processo e devolve o PID ou -1
        ld      sp, bp                    ; volta ao topo da pilha desta função
        pop     bp                        ; recupera o bp do chamador
        ret                               ; volta ao C com o resultado em r0

; int mata_processo(int pid)
_f_mata_processo:
        push    bp                        ; guarda o bp do chamador
        ld      bp, sp                    ; fixa a base para acessar o argumento
        ld      r1, (bp+4)                ; primeiro argumento do C: PID alvo
        ld      r0, SO_MATA_PROC          ; número da chamada de sistema
        trap    7                         ; entra no SO, se o chamador morreu, não volta
        ld      sp, bp                    ; volta ao topo da pilha desta função
        pop     bp                        ; recupera o bp do chamador
        ret                               ; volta ao C com o resultado em r0

; int espera_processo(int pid)
_f_espera_processo:
        push    bp                        ; guarda o bp do chamador
        ld      bp, sp                    ; fixa a base para acessar o argumento
        ld      r1, (bp+4)                ; primeiro argumento do C: PID que queremos esperar
        ld      r0, SO_ESPERA_PROC        ; número da chamada de sistema
        trap    7                         ; pode bloquear até o processo esperado morrer
        ld      sp, bp                    ; volta ao topo da pilha desta função
        pop     bp                        ; recupera o bp do chamador
        ret                               ; devolve em r0 sucesso ou erro da espera
