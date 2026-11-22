#include "disco.h"
#include "quadros.h"

// a trilha 0 da face 1 guarda os dados dos processos, cada posição da tabela usa um setor.
// o catálogo atual guarda os binários na face 0, separados da área de troca.
#define FACE_TROCA 1
#define TRILHA_TROCA 0

// implementado em ponte.asm, recebe o endereço físico e devolve o erro informado pela BIOS.
int bios_transfere_setor(int face, int trilha, int setor, int endereco, int escrita);

int disco_transfere_quadro(int face, int trilha, int setor, int quadro, int escrita) {
    // o destino da leitura ou a origem da escrita deve ser um quadro já entregue pelo gerenciador
    if(!quadros_em_uso(quadro)) return -1;

    // as portas recebem um byte por argumento. evita truncar um valor como 256 e acabar lendo outro setor
    // a geometria do disco é verificada pelo dispositivo
    if(face < 0 || face > 255 || trilha < 0 || trilha > 255 || setor < 0 || setor > 255) return -1;

    // o número do quadro vira o endereço físico do primeiro byte, e um setor ocupa o quadro inteiro
    int endereco = quadro * TAM_QUADRO;
    if(bios_transfere_setor(face, trilha, setor, endereco, escrita) != 0) return -1;

    return 0;
}

int disco_le_quadro(int face, int trilha, int setor, int quadro) {
    return disco_transfere_quadro(face, trilha, setor, quadro, 0);
}

int disco_le_troca(int setor, int quadro) {
    return disco_le_quadro(FACE_TROCA, TRILHA_TROCA, setor, quadro);
}

int disco_escreve_troca(int setor, int quadro) {
    return disco_transfere_quadro(FACE_TROCA, TRILHA_TROCA, setor, quadro, 1);
}