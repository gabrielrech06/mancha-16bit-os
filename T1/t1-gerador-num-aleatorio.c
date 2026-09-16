// a porta 0x0033 pertence ao dispositivo de aleatoriedade que foi adicionado ao simulador para o t1.
// cada leitura fornece um novo valor de 8 bits [0, 255].

#include "mancha.h"

int main(void) {
    int num;
    num = mancha_in(0x0033);
    puts("numero aleatorio:");
    print_int(num);
    putchar('\n');

    return 0;
}