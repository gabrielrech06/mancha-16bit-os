// o runtime do mancha não disponibiliza o time() de <time.h> nem algum outro acesso ao horario real.
// mantendo o simulador original, usei a lógica de usar um contador até alguma entrada como semente.

#include "mancha.h"

int main(void) {
    int semente = 0, num;
    puts("envie uma entrada para gerar o numero aleatorio:");

    // porta 2, bit 1: tem algum caractere na fila?
    while((mancha_in(2) & 2) == 0) {
        semente = semente + 1;
        if(semente == 32767) semente = 0;
    }

    while(getchar() != '\n'); // apenas para limpar a fila ao reiniciar a execução e gerar outro número

    num = (29 * (semente % 1024) + 7) % 1024;

    puts("numero aleatorio:");
    print_int(num);
    putchar('\n');

    return 0;
}