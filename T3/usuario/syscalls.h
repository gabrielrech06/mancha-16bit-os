#ifndef SYSCALLS_H
#define SYSCALLS_H

// chamadas de sistema disponíveis aos programas de usuário, implementadas em syscalls.asm.
int le_caractere();
int escreve_caractere(int c);
int cria_processo(int id_programa); // recebe um ID do catálogo e devolve PID ou -1.
int mata_processo(int pid);
int espera_processo(int pid);

#endif
