#include "programas.h"
#include "syscalls.h"

// cria 5 instâncias do mesmo filho antes de começar a esperar.
void init() {
    for(int pid = 2; pid <= 6; pid++) {
        if(cria_processo(PROGRAMA_FILHO) != pid) {
            escreve_caractere('!');
            escreve_caractere('\n');
            mata_processo(1);
            for(;;) {}
        }
    }

    // a espera pode retornar erro se o filho já morreu. o executor confere os seis PIDs.
    for(int pid = 2; pid <= 6; pid++) {
        espera_processo(pid);
    }
    mata_processo(1);
    for(;;) {}
}
