; essas rotinas fazem parte do módulo de usuário, com os números seguindo a lógica do T2
        .equ    SO_ESCREVE = 1           ; chamada de escrita no console
        .equ    SO_MATA_PROC = 3         ; chamada para encerrar um processo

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