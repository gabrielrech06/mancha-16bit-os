#include "syscalls.h"

// a primeira função desse módulo começa no endereço virtual 0, assim como a do init
void filho() {
    // as duas instâncias usam o mesmo endereço virtual 0 de dados, cada uma em seu quadro físico
    int *contador = (int *)0;
    *contador = *contador + 1;

    escreve_caractere('F');
    escreve_caractere('0' + *contador); // as duas devem imprimir F1, pois cada quadro começa zerado
    escreve_caractere('\n');

    // espera a morte do init. na demo, o init recebe q e mata este filho enquanto ele ainda espera
    espera_processo(1);
    for(;;) {}
}
