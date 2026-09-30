// constantes
#define MAX_PROCESSOS 16
#define TAM_PILHA 256
#define DISPONIVEL 0
#define PRONTO 1


// struct de um processo
struct Processo {
    int pid;                // identificador do processo
    int estado;             // estado atual da entrada na tabela, se está DISPONIVEL ou PRONTO para execução
    int quadro[16];         // guarda as palavras que `rete` restaura (r0-ip, depois sr-dl. o sp fica em quadro[6], ip quadro[7])
    int pilha[TAM_PILHA];   // pilha de execução do processo
};

int processo_atual = -1; // guardaum  índice da tabela, uso do -1 para indicar que nenhum processo está em execução
int proximo_pid = 1;    // contador para ter identificadores únicos
int pid_filho;  // pid do filho, retornado ao criar um novo processo


struct Processo processos[MAX_PROCESSOS]; // o vetor/tabela de processos

int so_cria_processo(int end_inicio);
int cria_processo(int end_inicio);  // função implementada em ponte.asm, já q o mcc não oferece trap em C e uma chamada C passa o argumento na pilha (a syscall espera em r0 e r1)
int mata_processo(int pid); // função implementada em ponte.asm

// segundo processo criado pelo `init`
void filho() {
    mata_processo(pid_filho); // filho se mata, CPU deve parar (halt)

    for(;;) {}
}

// o primeiro processo do SO!
void init() {
    pid_filho = cria_processo((int)filho);
    mata_processo(1); // mata o processo init, o filho deve sobreviver e passar a executar na CPU

    for(;;) {}
}


// copia 16 palavras de um quadro `src` para outro quadro `dest`
void copia_um_quadro(int *src, int*dest) {
    for(int i = 0; i < 16; i++) {
        dest[i] = src[i]; 
    }
}


// inicialização da tabela de processos, colocando o `init` como primeira entrada e copiando o quadro para CPU começar a executar
void init_processos(int *quadro_boot) {
    // inicializar a tabela com todas as entradas como DISPONIVEL
    for(int i = 0; i < MAX_PROCESSOS; i++) {
        processos[i].estado = DISPONIVEL;
    }

    processo_atual = -1;
    proximo_pid = 1;

    so_cria_processo((int)init);    // primeira posicao com o processo `init`, índice 0
    processo_atual = 0;

    // copia as 16 palavras do quadro do init em `quadro_boot`, onde a CPU começa a executar
    copia_um_quadro(processos[0].quadro, quadro_boot);
}


// salva na tabela o contexto do processo que estava em execução quando a interrupção chegou ao SO.
// `quadro_temp` é o endereço pilha_sistema - 32, vai ser passado na ponte em assembly.
// quando uma interrupção acontece, a CPU copia os registradores de um processo `A` para o quadro temporário em `quadro_temp`.
// então, `salva_quadro()` copia esse quadro para processos[`A`].quadro, tendo uma cópia que sobreviverá a proximas interrupções.
void salva_quadro(int *quadro_temp) {
    if(processo_atual == -1) return;  // se nao tem processo em execução, não faz nada

    copia_um_quadro(quadro_temp, processos[processo_atual].quadro);
}


// coloca no quadro da interrupção o contexto do processo escolhido.
// `quadro_temp` é o endereço pilha_sistema - 32, vai ser passado na ponte em assembly.
// retorna 0 se não tem processo à restaurar, 1 se restaurou.
// no fim de uma interrupção, digamos que escalonador escolhe o processo `B`.
// `restaura_quadro()` copia processos[`B`].quadro para `quadro_temp`.
// `rete` le o quadro temporário e coloca os registradores de `B` na CPU, e etnão `B` passa a executar.
int restaura_quadro(int *quadro_temp) {
    if(processo_atual == -1) return 0;  // se nao tem processo em execução, retorna 0

    copia_um_quadro(processos[processo_atual].quadro, quadro_temp);
    return 1;
}


// escalonador simples, seleciona o processo atual se ele estiver pronto, senão seleciona o primeiro pronto que achar na tabela de processos
int so_escalona() {
    // se tem processo em execução e ele está pronto, ele mesmo vai ser o selecionado
    if(processo_atual != -1 && processos[processo_atual].estado == PRONTO) return processo_atual;

    // senão, procura na tabela o primeiro registro pronto que achar e seleciona ele
    for(int i = 0; i < MAX_PROCESSOS; i++) {
        if(processos[i].estado == PRONTO) {
            processo_atual = i;
            return i;
        }
    }

    // se não tem processo para ser executado na tabela, atualiza `processo_atual` para -1
    processo_atual = -1;
    return -1;
}


// cria um processo pronto para executar 
// retorna o pid do novo processo criado, ou -1 se a tabela de processos estar cheia
int so_cria_processo(int end_inicio) {
    int pos_disp;

    // busca por uma posição disponivel
    for(pos_disp = 0; pos_disp < MAX_PROCESSOS; pos_disp++) {
        if(processos[pos_disp].estado == DISPONIVEL) break;
    }
    // se `pos_disp` for igual a `MAX_PROCESSOS`, significa que a tabela de processos está cheia, retorna -1
    if(pos_disp == MAX_PROCESSOS) return -1;

    // como a entrada pode ter pertencido a outro processo, zerar todas as 16 palavras desse quadro
    for(int j = 0; j < 16; j++) {
        processos[pos_disp].quadro[j] = 0;
    }

    // pid do novo processo
    processos[pos_disp].pid = proximo_pid;
    proximo_pid = proximo_pid + 1;

    processos[pos_disp].quadro[6] = (int)&processos[pos_disp].pilha[TAM_PILHA];     // `sp`, aponta depois do último elemento da pilha
    processos[pos_disp].quadro[7] = end_inicio;     // `ip`, a primeira instrução do processo
    processos[pos_disp].quadro[8] = 0;      // `sr`, o zero é modo usuário (S=0)
    // o restante do quadro começa zerado mesmo

    processos[pos_disp].estado = PRONTO;
    return processos[pos_disp].pid;
}


// mata.
// mata liberando a entrada na tabela de processos, então um novo processo pode ocupar aquela entrada.
// retorna 0 se conseguiu matar, -1 se não matou por não achar pelo `pid` fornecido. 
int so_mata_processo(int pid) {
    for(int i = 0; i < MAX_PROCESSOS; i++) {
        if(processos[i].estado != DISPONIVEL && processos[i].pid == pid) {
            processos[i].estado = DISPONIVEL;
            processos[i].pid = 0;
            return 0;
        }
    }

    return -1;
}

// trata a morte e decide se deve continuar, trocar de processo ou parar.
// usado para a decisão depois de chamar a syscall SO_MATA_PROC.
// retorna:
//      - -1 se não achou o PID para matar
//      - 0 se morreu outro processo e o atual continua executando
//      - 1 se o atual morreu e o quadro de outro processo já está pronto para o `rete`
//      - 2 se o processo atual morreu e não tem processo PRONTO na tabela de processos
int so_mata_e_escalona(int pid, int *quadro_temp) {
    int anterior;
    int matou;

    anterior = processo_atual;
    salva_quadro(quadro_temp);

    matou = so_mata_processo(pid);
    // não achou o processo para matar, BIOS devolve erro ao que chamou
    if(matou == -1) return -1;

    so_escalona();
    // se o so_escalona nao alterou `processo_atual`, significa que foi outro processo que morreu, o mesmo processo deve continuar em execução
    if(processo_atual == anterior) return 0;
    // o atual morreu, se outro processo foi escolhido, copia o quadro dele para o `rete`
    if(restaura_quadro(quadro_temp)) return 1;
    // chegou aqui, então `restaura_quadro` retornou 0, então o processo atual morreu e não tem processo PRONTO na tabela de processos
    return 2;
}
