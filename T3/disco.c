#include "disco.h"
#include "quadros.h"

// implementado em ponte.asm. recebe o endereço físico, devolve o erro informado pela BIOS.
int bios_le_setor(int face, int trilha, int setor, int endereco);

int disco_le_quadro(int face, int trilha, int setor, int quadro) {
    // a BIOS grava na memória física. só é permitido gravar em um quadro já entregue pelo gerenciador.
    if(!quadros_em_uso(quadro)) return -1;

    // as portas recebem um byte por argumento. evita truncar um valor como 256 e acabar lendo outro setor.
    // a geometria do disco é verificada pelo dispositivo
    if(face < 0 || face > 255 || trilha < 0 || trilha > 255 || setor < 0 || setor > 255) return -1;

    // o número do quadro vira o endereço físico do primeiro byte, e um setor ocupa o quadro inteiro
    int endereco = quadro * TAM_QUADRO;
    if(bios_le_setor(face, trilha, setor, endereco) != 0) return -1;

    return 0;
}