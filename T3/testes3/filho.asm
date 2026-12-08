; o filho entra em modo usuário e tenta ler logo depois da página de dados.
        .pub    apos_acesso_filho

        ld      r0, (0x0200)              ; a página virtual de dados 1 não está mapeada
apos_acesso_filho:                        ; IP já avançado que aparece no diagnóstico
        jmp     apos_acesso_filho         ; só executa se a leitura inválida voltar
