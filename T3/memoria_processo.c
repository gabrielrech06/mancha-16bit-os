#include "disco.h"
#include "memoria_processo.h"
#include "programas.h"
#include "quadros.h"

#define PRIMEIRA_PAGINA_DADOS 128     // a página virtual 0 de dados fica na segunda metade da tabela
#define PAGINA_SO_LEITURA 0x4000      // tipo 1 nos dois bits mais altos, bit de acesso inicialmente zerado
#define PAGINA_MODIFICAVEL 0xC000     // tipo 3 nos dois bits mais altos, bit de acesso inicialmente zerado
#define MASCARA_TIPO_PAGINA 0xC000
#define MASCARA_NUMERO_QUADRO 0x1FFF  // os 13 bits inferiores da entrada guardam o número do quadro
#define SR_USUARIO_PAGINADO 0x4000    // P=1 e S=I=D=0

#define NUM_PROGRAMAS 2
#define SETORES_POR_TRILHA 18
#define TRILHAS_POR_FACE 40

// catálogo na ordem dos IDs de programas.h e dos binários concatenados no Makefile
struct Programa {
    int primeiro_setor; // setor linear desde o início do disco
    int paginas_codigo; // cada página de código ocupa um setor de 512 bytes
};

struct Programa catalogo[NUM_PROGRAMAS];

void memoria_inicializa_catalogo() {
    catalogo[PROGRAMA_INIT].primeiro_setor = 0;
    catalogo[PROGRAMA_INIT].paginas_codigo = 2;
    catalogo[PROGRAMA_FILHO].primeiro_setor = 2;
    catalogo[PROGRAMA_FILHO].paginas_codigo = 1;
}

// só os bits de tipo, acesso e número do quadro compõem a entrada, extraímos o quadro sem os bits de controle.
void memoria_libera_pagina(int *entrada) {
    if((*entrada & MASCARA_TIPO_PAGINA) != 0) {
        quadros_libera(*entrada & MASCARA_NUMERO_QUADRO);
    }
    *entrada = 0;
}

void memoria_libera_processo(int *tabela, int paginas_codigo) {
    // percorre as páginas do binário, liberando só as que chegaram a ser carregadas.
    for(int i = 0; i < paginas_codigo; i++) {
        memoria_libera_pagina(&tabela[i]);
    }
    memoria_libera_pagina(&tabela[PRIMEIRA_PAGINA_DADOS]);
}

int memoria_carrega_pagina_codigo(int id_programa, int pagina, int *tabela) {
    if(id_programa < 0 || id_programa >= NUM_PROGRAMAS) return -1;
    if(pagina < 0 || pagina >= PRIMEIRA_PAGINA_DADOS) return -1;
    if(pagina >= catalogo[id_programa].paginas_codigo) return -1;
    if((tabela[pagina] & MASCARA_TIPO_PAGINA) != 0) return -1;

    // cada página de código corresponde a um setor, contando a partir do início do binário
    int setor_linear = catalogo[id_programa].primeiro_setor + pagina;
    int trilha_linear = setor_linear / SETORES_POR_TRILHA;
    int face = trilha_linear / TRILHAS_POR_FACE;
    int trilha = trilha_linear % TRILHAS_POR_FACE;
    int setor = setor_linear % SETORES_POR_TRILHA;

    int quadro_codigo = quadros_reserva();
    if(quadro_codigo == -1) return -1;

    // a tabela só deve apontar para o quadro depois que o disco terminar de preencher a página
    if(disco_le_quadro(face, trilha, setor, quadro_codigo) != 0) {
        quadros_libera(quadro_codigo);
        return -1;
    }

    tabela[pagina] = PAGINA_SO_LEITURA | quadro_codigo;
    return 0;
}

int memoria_prepara_processo(int id_programa, int *tabela, int *contexto) {
    if(id_programa < 0 || id_programa >= NUM_PROGRAMAS) return -1;

    int paginas_codigo = catalogo[id_programa].paginas_codigo;
    if(paginas_codigo < 1 || paginas_codigo > PRIMEIRA_PAGINA_DADOS) return -1;

    // a tabela já está vazia, seja pela inicialização ou pela liberação do processo anterior.
    // cada entrada de código só é preenchida quando a busca dessa página causa uma interrupção 5.
    int quadro_dados = quadros_reserva();
    if(quadro_dados == -1) return -1;

    // limpa a área de dados e pilha antes de entregar a página ao processo, uma palavra de cada vez
    int *dados = (int *)(quadro_dados * TAM_QUADRO);
    for(int i = 0; i < TAM_QUADRO / sizeof(int); i++) {
        dados[i] = 0;
    }
    tabela[PRIMEIRA_PAGINA_DADOS] = PAGINA_MODIFICAVEL | quadro_dados;

    // preenche o contexto na ordem que o `rete` vai desempilhar os registradores
    for(int i = 0; i < 16; i++) {
        contexto[i] = 0;
    }
    contexto[6] = TAM_QUADRO; // sp virtual: o primeiro push decrementa para 510, dentro da página de dados
    contexto[7] = 0;          // ip virtual: primeira instrução do módulo isolado
    contexto[8] = SR_USUARIO_PAGINADO;
    contexto[12] = (int)tabela; // s4 é o `pt` com paginação ligada

    return paginas_codigo;
}
