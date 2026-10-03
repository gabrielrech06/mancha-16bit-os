#include "syscalls.h"

#define DEMO_CPU 0
#define DEMO_BLOQUEIO 1
#define DEMONSTRACAO DEMO_BLOQUEIO // escolhe o cenário de demonstração. a política do escalonador fica em kernel.c!

#define REPETICOES_INIT 20    // usado na DEMO_CPU: quantidade de letras 'O' que o init imprime antes de morrer
#define TRABALHO_POR_LETRA 600 // iterações de cálculo entre as impressões (não é uma medida de quantum)

// as demos mostram dois tipos de uso da CPU. DEMONSTRACAO escolhe o programa aqui, o ESCALONADOR pode ser escolhido em kernel.c
//
// DEMO_CPU:
// - o init cria um filho. o init imprime 'O' e o filho imprime 'I'.
// - entre as impressões, os dois fazem cálculo em trabalho_cpu(), que pode ser interrompido pelo relógio.
// - a saída do console ta sempre pronto no simulador, então escrever não bloqueia os processos.
// - eles normalmente usam o quantum inteiro. quando a fatia acaba, voltam ao final da fila.
// - na política de prioridade, consumir fatias inteiras faz os valores dos dois crescerem de forma parecida.
//   por isso, essa demo mostra bem a preempção, mas a saída tende a ser parecida nas duas políticas de escalonamento.
// - depois de imprimir `REPETICOES_INIT` letras 'O', o init mata o filho e depois se mata. o SO dá halt.
//
// DEMO_BLOQUEIO:
// - o init cria dois filhos, que imprimem 'O' e 'I' e fazem cálculo entre as impressões.
// - o próprio init vira um leitor, chama le_caractere() e bloqueia enquanto não tem entrada.
// - como ele costuma bloquear antes de gastar a fatia inteira, seu valor de prioridade fica menor.
//   um valor menor significa maior prioridade para executar.
// - quando chega entrada, o SO completa a leitura e coloca o init no final da fila de prontos.
// - o processo que já estava executando continua até perder a CPU. desbloquear o leitor não o preempta.
// - na próxima seleção, o round-robin escolhe o primeiro da fila. já a prioridade pode escolher o leitor,
//   mesmo com outro processo esperando à frente. os dois filhos criam essa situação para comparar as políticas de escalonamento.
// - quando o leitor consegue executar, imprime o caractere entre colchetes, como [x], e espera outra entrada.
// - o comando Ex vai imprimir no console [x], o Eq encerra a demo, com o init matando os dois filhos, termina a linha e se mata. o SO dá halt.


// simula um trecho de trabalho que ocupa a CPU, sem fazer E/S.
// o relógio pode interromper o processo no meio desse laço e retomá-lo depois.
void trabalho_cpu() {
    for(int i = 0; i < TRABALHO_POR_LETRA; i++) {}  // o mcc não otimiza esse for. o teste e o incremento executam instruções
}

// imprime 'I' e calcula, até o init mandar matar.
void filho() {
    for(;;) {
        escreve_caractere('I');
        trabalho_cpu();
    }
}

#if DEMONSTRACAO == DEMO_CPU

// primeiro processo: cria o filho, imprime 'O' e calcula.
// a escrita do console está sempre pronta no simulador, então a alternância vem do quantum mesmo.
void init() {
    int pid_filho = cria_processo((int)filho);
    if(pid_filho == -1) {
        escreve_caractere('!'); // só para indicar falha na criação do processo
        mata_processo(1);
        for(;;) {}
    }

    for(int i = 0; i < REPETICOES_INIT; i++) {
        escreve_caractere('O');
        trabalho_cpu();
    }

    mata_processo(pid_filho); // retira o filho da fila e libera sua entrada na tabela
    escreve_caractere('\n');  // termina a linha depois que o filho deixou de imprimir
    mata_processo(1);         // se mata. sem processos vivos, o SO dá halt

    for(;;) {} // o processo morto não retorna para quem chamou sua função inicial
}

#else

// outro processo de cálculo, usado na demonstração com bloqueio.
void filho_o() {
    for(;;) {
        escreve_caractere('O');
        trabalho_cpu();
    }
}

// cria dois processos de cálculo e passa a esperar caracteres.
// quando o init bloqueia cedo, seu valor de prioridade diminui.
// ao desbloquear, entra no final da fila, mas a política de prioridade pode escolhê-lo antes de quem está à frente.
void init() {
    int pid_o = cria_processo((int)filho_o);
    int pid_i = cria_processo((int)filho);

    if(pid_o == -1 || pid_i == -1) {
        // mata qualquer filho que tenha sido criado antes da falha.
        if(pid_o != -1) mata_processo(pid_o);
        if(pid_i != -1) mata_processo(pid_i);
        escreve_caractere('!');
        mata_processo(1);
        for(;;) {}
    }

    for(;;) {
        int caractere = le_caractere(); // sem entrada, bloqueia. os filhos continuam usando a CPU.

        if(caractere == 'q') break; // termina a demonstração quando é enviado 'q'.

        // como o comando E do simulador também envia newline, tem que ignorar esse caractere na demo
        if(caractere != '\n') {
            escreve_caractere('[');
            escreve_caractere(caractere); // marca na saída o momento em que o leitor conseguiu executar
            escreve_caractere(']');
        }
    }

    mata_processo(pid_o); // remove da fila o filho que imprimia 'O'
    mata_processo(pid_i); // remove da fila o filho que imprimia 'I'
    escreve_caractere('\n');
    mata_processo(1); // todos os filhos morreram. a morte do init encerra a demo.

    for(;;) {}
}

#endif