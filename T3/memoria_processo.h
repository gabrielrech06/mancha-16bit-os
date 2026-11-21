#ifndef MEMORIA_PROCESSO_H
#define MEMORIA_PROCESSO_H

#define ENTRADAS_TABELA_PAGINAS 256

// registra em quais setores estão os programas que vem na imagem de disco.
void memoria_inicializa_catalogo();

// recebe uma tabela de páginas vazia. devolve a quantidade de páginas de código ou -1 em caso de erro.
int memoria_prepara_processo(int id_programa, int *tabela, int *contexto);

// devolve os quadros mapeados e apaga as entradas usadas na tabela de páginas do processo.
void memoria_libera_processo(int *tabela, int paginas_codigo);

#endif
