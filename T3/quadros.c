#include "quadros.h"

// mapa da memória física (cada quadro tem 512 bytes):
//
// quadros                         destino
// 0 até primeiro_livre - 1        BIOS, vetor de interrupções e kernel
// primeiro_livre até 103          disponíveis para processos
// 104 a 111 (0xD000 a 0xDFFF)     pilha do núcleo, cresce para baixo a partir de 0xE000
// 112 a 119 (0xE000 a 0xEFFF)     pilha de interrupções, cresce para baixo a partir de 0xF000
// 120 a 127 (0xF000 a 0xFFFF)     disponíveis para processos
// 128 a 2047 (acima de 0xFFFF)    reservados nessa etapa, fora do alcance direto do disco
//
// primeiro_livre depende do tamanho da imagem do SO. se terminar no meio de um quadro, começamos pelo seguinte

#define QUADRO_RESERVADO 0
#define QUADRO_LIVRE 1
#define QUADRO_EM_USO 2

// reservamos 4 KiB para cada uma das duas pilhas do SO
#define INICIO_QUADROS_PILHAS 104
#define FIM_QUADROS_PILHAS 120 // primeiro quadro depois das duas pilhas

// a BIOS de disco só recebe 16 bits de endereço.
// só os quadros 0 a 127 podem receber um setor diretamente, embora a MMU enxergue toda a memória física.
#define LIMITE_QUADROS_DISCO 128

// o índice é o número do quadro. o endereço do primeiro byte é quadro * TAM_QUADRO.
char estado_quadros[TOTAL_QUADROS];

int quadros_inicializa(int primeiro_livre) {
    // começa com tudo RESERVADO, assim um limite inválido não deixa quadros disponíveis.
    for(int i = 0; i < TOTAL_QUADROS; i++) {
        estado_quadros[i] = QUADRO_RESERVADO;
    }

    // o quadro 0 tem o vetor de interrupções e a imagem do SO deve acabar antes das pilhas
    if(primeiro_livre < 1 || primeiro_livre > INICIO_QUADROS_PILHAS) return -1;

    // libera os quadros inteiros entre o fim da imagem do SO e o início das pilhas.
    // primeiro_livre já foi arredondado para cima por quem calculou o fim da imagem.
    for(int i = primeiro_livre; i < INICIO_QUADROS_PILHAS; i++) {
        estado_quadros[i] = QUADRO_LIVRE;
    }

    // depois das pilhas ainda temos os quadros 120 a 127 ao alcance do disco.
    for(int i = FIM_QUADROS_PILHAS; i < LIMITE_QUADROS_DISCO; i++) {
        estado_quadros[i] = QUADRO_LIVRE;
    }

    return 0;
}

int quadros_reserva() {
    // escolhe o primeiro livre pela ordem física. a busca só vai até o limite do disco.
    for(int i = 0; i < LIMITE_QUADROS_DISCO; i++) {
        if(estado_quadros[i] == QUADRO_LIVRE) {
            estado_quadros[i] = QUADRO_EM_USO;
            return i;
        }
    }

    return -1;
}

int quadros_em_uso(int quadro) {
    // valida o índice antes de acessar a tabela
    if(quadro < 0 || quadro >= LIMITE_QUADROS_DISCO) return 0;

    return estado_quadros[quadro] == QUADRO_EM_USO;
}

int quadros_libera(int quadro) {
    // só libera um quadro entregue pelo gerenciador, isso protege o SO e evita devolver duas vezes
    if(!quadros_em_uso(quadro)) return -1;

    estado_quadros[quadro] = QUADRO_LIVRE;
    return 0;
}
