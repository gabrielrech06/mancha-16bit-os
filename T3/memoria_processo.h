#ifndef MEMORIA_PROCESSO_H
#define MEMORIA_PROCESSO_H

#define ENTRADAS_TABELA_PAGINAS 256

// registra em quais setores estão os programas que vem na imagem de disco.
void memoria_inicializa_catalogo();

// carrega uma página de código ausente. retorna 0 se mapeou ou -1 se falhou.
int memoria_carrega_pagina_codigo(int id_programa, int pagina, int *tabela);

// recebe uma tabela vazia e mapeia só dados e pilha. retorna o tamanho do código em páginas ou -1.
int memoria_prepara_processo(int id_programa, int *tabela, int *contexto);

// devolve os quadros mapeados e apaga as entradas usadas na tabela de páginas do processo.
void memoria_libera_processo(int *tabela, int paginas_codigo);

#endif
