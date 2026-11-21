#include "programas.h"
#include "syscalls.h"

// primeiro programa de usuário, o SO entra aqui com ip = 0 e o PID do init é 1.
void init() {
    escreve_caractere('3');
    escreve_caractere('\n');

    // o mesmo ID carrega o mesmo binário duas vezes, e os PIDs identificam instâncias distintas
    int pid_filho_a = cria_processo(PROGRAMA_FILHO);
    int pid_filho_b = cria_processo(PROGRAMA_FILHO);

    if(pid_filho_a == -1 || pid_filho_b == -1) {
        if(pid_filho_a != -1) mata_processo(pid_filho_a);
        if(pid_filho_b != -1) mata_processo(pid_filho_b);
        escreve_caractere('!');
        mata_processo(1);
        for(;;) {}
    }

    // o init bloqueia na leitura, dando a CPU aos filhos. depois de ver os dois F1, envie q!
    while(le_caractere() != 'q') {}
    mata_processo(pid_filho_a);
    mata_processo(pid_filho_b);
    mata_processo(1);

    // se a chamada falhar, não tem um endereço de retorno para essa função
    for(;;) {}
}
