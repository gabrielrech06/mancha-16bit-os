#ifndef SYSCALLS_H
#define SYSCALLS_H

// chamadas que os programas podem fazer ao SO.
// essas funções são as implementadas em ponte.asm e traduzem os argumentos do C e executam trap 7.
int cria_processo(int end_inicio);  // recebe o endereço da função inicial e retorna PID, ou -1 se não conseguir criar
int mata_processo(int pid);         // retorna 0 se matou, ou -1 se o processo não existe
int espera_processo(int pid);       // bloqueia até o alvo morrer. retorna 0, ou -1 se a espera for inválida
int le_caractere();                 // retorna um caractere. sem entrada, o processo bloqueia
int escreve_caractere(int c);       // retorna 0 depois de escrever. sem saída pronta, o processo bloqueia

#endif