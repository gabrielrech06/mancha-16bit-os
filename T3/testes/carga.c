#include "syscalls.h"

#define RODADAS 12

// cada rotina de cálculo mora em uma página de código distinta, em paginas.asm.
int pagina_a();
int pagina_b();
int pagina_c();
int pagina_d();

// esse módulo ocupa o lugar do init no disco de teste, começa no endereço virtual 0.
void init() {
    int soma = 0;
    for(int i = 0; i < RODADAS; i++) {
        // a página A é mais frequente
        soma = soma + pagina_a();
        soma = soma + pagina_b();
        soma = soma + pagina_a();
        soma = soma + pagina_c();
        soma = soma + pagina_a();
        soma = soma + pagina_d();
    }

    // a soma por rodada é 1 + 2 + 1 + 3 + 1 + 4, só imprime OK se a carga toda terminou.
    if(soma == RODADAS * 12) {
        escreve_caractere('O');
        escreve_caractere('K');
    }
    else escreve_caractere('!');
    escreve_caractere('\n');
    mata_processo(1);
    for(;;) {}
}