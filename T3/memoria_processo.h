#ifndef MEMORIA_PROCESSO_H
#define MEMORIA_PROCESSO_H

#define ENTRADAS_TABELA_PAGINAS 256
#define PAGINA_SO_LEITURA 0x4000    // tipo 1 nos 2 bits mais altos, bit de acesso inicialmente zerado
#define PAGINA_LIMPA 0x8000         // tipo 2: a cópia no disco ainda vale
#define PAGINA_MODIFICAVEL 0xC000   // tipo 3: precisa gravar no disco antes de substituir
#define MASCARA_TIPO_PAGINA 0xC000

// registra em quais setores estão os programas que vem na imagem de disco.
void memoria_inicializa_catalogo();

// carrega uma página ausente e preserva a entrada do início da instrução, se já estiver presente. retorna 0 ou -1.
int memoria_carrega_pagina_codigo(int id_programa, int pid, int pagina, int *tabela, int *preservada);

// recebe uma tabela vazia e mapeia só dados e pilha. retorna o tamanho do código em páginas ou -1.
int memoria_prepara_processo(int id_programa, int pid, int setor_troca, int *tabela, int *contexto);

// garante que a página de dados esteja presente antes de executar. retorna 0 ou -1.
int memoria_restaura_dados(int pid, int setor_troca, int *tabela);

// devolve os quadros mapeados e apaga as entradas usadas na tabela de páginas do processo.
void memoria_libera_processo(int *tabela, int paginas_codigo);

#endif
