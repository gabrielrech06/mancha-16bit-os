; controlador na página 0. as 4 páginas de cálculo vem de testes/paginas.asm!!!
; as rotinas de cálculo alteram r0. r1 a r4 continuam vivos entre as chamadas.
        .equ    ID_A = 65
        .equ    ID_E = 69
        .equ    RODADAS = 6

_f_filho:
        call    _f_le_caractere           ; recebe a letra e pode bloquear na pilha de usuário
        ld      r1, r0                    ; conserva o id no registrador
        call    valores_iniciais          ; calcula a soma e a marca a partir da letra
        ld      r2, r0                    ; inicia o acumulador no registrador
        ld      r3, r4                    ; mantém a marca no registrador durante a carga
        ld      r4, RODADAS               ; inicialmente faltam todas as rodadas
        ld      bp, sp                    ; fixa a base das variáveis locais
        push    r1                        ; bp-2 guarda o id
        push    r2                        ; bp-4 guarda a soma esperada
        push    r3                        ; bp-6 guarda o valor de conferência/marca
        push    r4                        ; bp-8 guarda as rodadas restantes

rodada:
        call    _f_pagina_a               ; vai para a primeira página de cálculo
        cmp     r0, 1                     ; confere o retorno de A
        jmpc    ne, falhou                ; interrompe o teste se o valor veio errado
        add     r2, r0                    ; atualiza a soma mantida no registrador
        call    _f_pagina_b               ; executa B em outra página
        cmp     r0, 2                     ; confere o retorno de B
        jmpc    ne, falhou                ; registra o erro de cálculo
        add     r2, r0                    ; acumula a contribuição de B
        call    _f_pagina_a               ; volta a A, que é a rotina mais frequente
        cmp     r0, 1                     ; confere o segundo retorno de A
        jmpc    ne, falhou                ; registra o erro de cálculo
        add     r2, r0                    ; acumula a segunda contribuição de A
        call    _f_pagina_c               ; executa C em outra página
        cmp     r0, 3                     ; confere o retorno de C
        jmpc    ne, falhou                ; registra o erro de cálculo
        add     r2, r0                    ; acumula a contribuição de C
        call    _f_pagina_a               ; executa A pela terceira vez na rodada
        cmp     r0, 1                     ; confere o terceiro retorno de A
        jmpc    ne, falhou                ; registra o erro de cálculo
        add     r2, r0                    ; acumula a terceira contribuição de A
        call    _f_pagina_d               ; executa D na última página
        cmp     r0, 4                     ; confere o retorno de D
        jmpc    ne, falhou                ; registra o erro de cálculo
        add     r2, r0                    ; completa a soma da rodada

        ld      r0, (bp+-4)                ; lê a soma esperada da pilha
        add     r0, 12                    ; a contribuição fixa de uma rodada é 12
        cmp     r0, r2                    ; compara com a soma dos retornos das funções
        jmpc    ne, falhou                ; detecta divergência entre pilha e contexto
        st      r0, (bp+-4)                ; guarda a referência para a próxima rodada
        ld      r0, (bp+-2)                ; relê o id local
        cmp     r0, r1                    ; confere o id que ficou no registrador
        jmpc    ne, falhou                ; detecta troca de identidade ou perda de dados
        ld      r0, (bp+-6)                ; relê o valor de conferência
        cmp     r0, r3                    ; confere o valor que atravessou as chamadas
        jmpc    ne, falhou                ; detecta alteração indevida do valor
        ld      r0, (bp+-8)                ; lê a contagem da pilha
        sub     r0, 1                     ; desconta a rodada na cópia da pilha
        st      r0, (bp+-8)                ; registra o novo valor local
        sub     r4, 1                     ; desconta também na cópia do registrador
        cmp     r0, r4                    ; compara as duas contagens
        jmpc    ne, falhou                ; detecta perda de contagem
        cmp     r4, 0                     ; verifica se faltam rodadas
        jmpc    ne, rodada                ; repete a mesma sequência de páginas

        cmp     r1, ID_A                  ; A pode imprimir sem esperar outro filho
        jmpc    eq, confere_final         ; confere os valores finais mesmo sem espera
        push    r1                        ; preserva a letra que a syscall vai sobrescrever
        ld      r0, r1                    ; calcula o PID do filho que imprime antes
        sub     r0, 64                    ; B espera o PID 2, C espera o PID 3, e assim por diante
        push    r0                        ; passa o PID anterior à chamada de espera
        call    _f_espera_processo        ; só ordena as mensagens, o cálculo já acabou
        add     sp, 2                     ; remove o argumento ao voltar ou se A já morreu
        pop     r1                        ; recupera a letra depois do atendimento
confere_final:
        ld      r0, (bp+-2)                ; confirma o id guardado nas variáveis locais
        cmp     r0, r1                    ; compara a cópia local com a letra recuperada
        jmpc    ne, falhou                ; rejeita perda de dados após o bloqueio
        cmp     r2, (bp+-4)               ; reconfere a soma guardada na pilha
        jmpc    ne, falhou                ; rejeita divergência após a espera
        cmp     r3, (bp+-6)               ; reconfere a marca guardada na pilha
        jmpc    ne, falhou                ; rejeita a marca de outro filho
        cmp     r4, (bp+-8)               ; reconfere a contagem após a última rodada
        jmpc    ne, falhou                ; rejeita mudança no contador da pilha
        call    valores_iniciais          ; recalcula as referências a partir da letra
        add     r0, 72                    ; seis rodadas somam 6 * 12
        cmp     r2, r0                    ; confere a soma correspondente ao filho
        jmpc    ne, falhou                ; só anuncia sucesso com a soma correta
        cmp     r3, r4                    ; confere a marca correspondente ao filho
        jmpc    ne, falhou                ; só anuncia sucesso com a marca correta
        ld      r0, r1                    ; imprime a letra que identifica o filho
        call    imprime                   ; envia a letra pelo console do SO
        ld      r0, 32                    ; espaço antes de OK
        call    imprime                   ; envia o espaço
        ld      r0, 79                    ; primeira letra de OK
        call    imprime                   ; envia O
        ld      r0, 75                    ; segunda letra de OK
        call    imprime                   ; envia K
        ld      r0, 10                    ; fim da linha de sucesso
        call    imprime                   ; envia a quebra de linha
        ld      r0, (bp+-2)                ; recupera a letra após as chamadas de console
        sub     r0, 63                    ; as letras A a E correspondem aos PIDs 2 a 6
        push    r0                        ; passa o próprio PID
        call    _f_mata_processo          ; termina e acorda o init se estiver esperando
falhou:
        ld      r0, 33                    ; marca erro se a validação ou a morte falhar
        call    imprime                   ; envia !
        ld      r0, 10                    ; separa o erro das outras mensagens
        call    imprime                   ; envia a quebra de linha
espera_erro:
        call    _f_le_caractere           ; aguarda o fim do teste com erro
        jmp     espera_erro               ; o executor registra se atingir o limite
imprime:
        push    r0                        ; passa o caractere para a rotina de usuário
        call    _f_escreve_caractere      ; escreve via syscall existente
        add     sp, 2                     ; remove o argumento sem tocar nas variáveis locais
        ret                               ; volta ao controlador

; recebe a letra em r1. devolve a soma em r0 e a marca em r4.
valores_iniciais:
        cmp     r1, ID_A                  ; rejeita letras antes de A
        jmpc    lt, falhou                ; o controlador só aceita cinco identidades
        cmp     r1, ID_E                  ; rejeita letras depois de E
        jmpc    gt, falhou                ; evita calcular valores para entradas inválidas
        ld      r0, r1                    ; converte a letra em índice de 0 a 4
        sub     r0, ID_A                  ; usa A como origem
        ld      r4, r0                    ; parte do mesmo índice para calcular a marca
        mul     r4, 0x1111                ; diferença entre duas marcas consecutivas
        add     r4, 0x1234                ; soma a marca inicial de A
        mul     r0, 2000                  ; diferença entre duas somas consecutivas
        add     r0, 1000                  ; soma o valor inicial de A
        ret                               ; retorna os dois valores ao controlador
