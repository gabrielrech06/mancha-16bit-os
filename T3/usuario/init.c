int escreve_caractere(int c);
int mata_processo(int pid);

// primeiro programa de usuário, o SO entra aqui com ip = 0 e o PID do init é 1.
void init() {
    escreve_caractere('3');
    escreve_caractere('\n');
    mata_processo(1);

    // se a chamada falhar, não tem um endereço de retorno para essa função
    for(;;) {}
}
