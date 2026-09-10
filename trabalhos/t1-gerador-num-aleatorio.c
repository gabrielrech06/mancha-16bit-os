// O programa incrementa um contador enquanto aguarda uma entrada.
// O valor obtido depende de quantas iterações foram executadas até a chegada do caractere,
// variando conforme o tempo de resposta do usuário.

#include "mancha.h"

int main(void) {
    int num = 0;

    puts("envie uma entrada para gerar o numero aleatorio:");

    /* porta 2, bit 1: existe caractere na fila? */
    while((mancha_in(2) & 2) == 0) {
        num = num + 1;
        if(num == 32767) num = 0;
    }

    getchar(); /* consome um caractere recebido */

    puts("numero aleatorio:");
    print_int(num);
    putchar('\n');

    return 0;
}