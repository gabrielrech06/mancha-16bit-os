; montado depois de carga.asm e syscalls.asm, que juntos ficam na página 0.
; o primeiro espaço avança 512 bytes, os outros completam 512 contando os 18 bytes da rotina.
; os símbolos permitem ao script conferir que cada rotina cabe na página prevista.
        .pub    _f_init, fim_controle, _f_pagina_a, fim_pagina_a, _f_pagina_b, fim_pagina_b, _f_pagina_c, fim_pagina_c, _f_pagina_d, fim_pagina_d
fim_controle:
        .ds     256                        ; pula para a página 1 sem fixar endereço físico
_f_pagina_a:
        ld      r0, 11000                  ; iterações, duas instruções por volta do laço
laco_a:
        sub     r0, 1                      ; reduz a quantidade de trabalho restante
        jmpc    ne, laco_a                 ; faz o laço atravessar um intervalo de relógio de 20000 passos
        ld      r0, 1                      ; devolve a contribuição dessa página para a soma
        ret                                ; volta ao controlador na página 0
fim_pagina_a:
        .ds     247                        ; 18 bytes da rotina A + 494 bytes livres, avança uma página
_f_pagina_b:
        ld      r0, 11000                  ; mesma quantidade de trabalho da página A
laco_b:
        sub     r0, 1                      ; desconta uma iteração
        jmpc    ne, laco_b                 ; continua até zerar o contador
        ld      r0, 2                      ; devolve o valor da página B
        ret                                ; volta ao controlador
fim_pagina_b:
        .ds     247                        ; completa a distância de uma página após a rotina B
_f_pagina_c:
        ld      r0, 11000                  ; mesma quantidade de trabalho das outras páginas
laco_c:
        sub     r0, 1                      ; desconta uma iteração
        jmpc    ne, laco_c                 ; continua até zerar o contador
        ld      r0, 3                      ; devolve o valor da página C
        ret                                ; volta ao controlador
fim_pagina_c:
        .ds     247                        ; completa a distância de uma página após a rotina C
_f_pagina_d:
        ld      r0, 11000                  ; mesma quantidade de trabalho das outras páginas
laco_d:
        sub     r0, 1                      ; desconta uma iteração
        jmpc    ne, laco_d                 ; continua até zerar o contador
        ld      r0, 4                      ; devolve o valor da página D
        ret                                ; volta ao controlador
fim_pagina_d:
