; o init começa no endereço virtual 0, em modo usuário paginado.
        .pub    apos_acesso_init

        ld      r0, 1                     ; ID do programa filho no catálogo
        push    r0                        ; passa o ID à chamada de criação
        call    _f_cria_processo
        add     sp, 2
        cmp     r0, 2                     ; o primeiro filho deve receber PID 2
        jmpc    ne, falhou

        push    r0                        ; passa o PID retornado à chamada de espera
        call    _f_espera_processo       ; bloqueia até o filho morrer
        add     sp, 2
        cmp     r0, 0                     ; espera concluída com sucesso
        jmpc    ne, falhou

        ld      r0, 79                    ; O
        call    imprime
        ld      r0, 75                    ; K
        call    imprime
        ld      r0, 10                    ; fim da confirmação
        call    imprime

        ld      r0, (0x0200)              ; leitura na página virtual de dados ausente
apos_acesso_init:                         ; IP já avançado que aparece no diagnóstico
falhou:
        ld      r0, 33                    ; ! se a leitura voltar ou alguma syscall falhar
        call    imprime
        ld      r0, 10
        call    imprime
para:
        jmp     para                      ; o executor registra limite se o SO não encerrar

imprime:
        push    r0
        call    _f_escreve_caractere
        add     sp, 2
        ret
