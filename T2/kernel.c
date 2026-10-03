// constantes
#define MAX_PROCESSOS 16
#define TAM_PILHA 256
#define DISPONIVEL 0
#define PRONTO 1
#define BLOQUEADO 2
#define EXECUTANDO 3
#define SEM_BLOQUEIO 4
#define ESPERA_LEITURA 5
#define ESPERA_ESCRITA 6
#define ESPERA_PROCESSO 7

#define QUANTUM 4   // quantidade de interrupções do relógio por fatia de execução na CPU
#define ESCALA_PRIORIDADE 1000 // como não tem float, 1000 aqui representa 1.0. logo, 500 representa 0.5
#define ESCALONADOR_ROUND_ROBIN 0
#define ESCALONADOR_PRIORIDADE 1
#define ESCALONADOR ESCALONADOR_PRIORIDADE // política do escalonador usada na compilação, mudar aqui para testar nas demos


// struct de um processo
struct Processo {
    int pid;                // identificador do processo
    int estado;             // estado atual da entrada na tabela (DISPONIVEL, PRONTO, BLOQUEADO ou EXECUTANDO)
    int quadro[16];         // guarda as palavras que `rete` restaura (r0-ip, depois sr-dl. o sp fica em quadro[6], ip quadro[7])
    int pilha[TAM_PILHA];   // pilha de execução do processo
    int prioridade;         // valor na escala de 1000. quanto menor, maior a prioridade para executar
    int motivo_bloqueio;    // motivo do bloqueio, logo, o que o processo precisa para voltar a PRONTO
    int pid_esperando;      // PID do processo que está se esperando a morte
    int char_pendente;      // caractere pendente para escrita
};

int processo_atual = -1; // guardaum  índice da tabela, uso do -1 para indicar que nenhum processo está em execução
int fila_prontos[MAX_PROCESSOS]; // índices dos processos prontos, na ordem de execução
int quantidade_prontos = 0; // quantidade de posições ocupadas na fila de prontos
int proximo_pid = 1;    // contador para ter identificadores únicos
int quantum_restante = 0; // interrupções restantes da fatia do processo atual


struct Processo processos[MAX_PROCESSOS]; // o vetor/tabela de processos

int so_cria_processo(int end_inicio);
int so_escalona();
void init(); // primeiro processo, definido em programas.c. o kernel precisa do endereço dele para criar.

// acesso ao console para o C do kernel, executado em modo supervisor!
int console_tem_entrada(); // quantidade de caracteres disponíveis no buffer da BIOS
int console_le(); // retira um caractere, deve ser chamado só quando tem entrada
int console_pode_escrever(); // diferente de 0 se o console aceita um caractere de saída
void console_escreve(int c); // escreve um caractere no console

// copia 16 palavras de um quadro `src` para outro quadro `dest`
void copia_um_quadro(int *src, int*dest) {
    for(int i = 0; i < 16; i++) {
        dest[i] = src[i]; 
    }
}

// coloca o índice de um processo no final da fila.
// cada processo PRONTO deve aparecer uma única vez na fila.
void so_fila_insere(int indice) {
    fila_prontos[quantidade_prontos] = indice;
    quantidade_prontos++;
}

// remove um índice da fila, mantendo a ordem dos demais.
// também serve para tirar um processo PRONTO que foi morto.
void so_fila_remove(int indice) {
    for(int i = 0; i < quantidade_prontos; i++) {
        if(fila_prontos[i] == indice) {
            // desloca os seguintes para preencher a posição que foi removida
            for(int j = i; j < quantidade_prontos - 1; j++) {
                fila_prontos[j] = fila_prontos[j + 1];
            }

            quantidade_prontos--;
            return;
        }
    }
}

// atualiza a prioridade conforme a fração do quantum usada pelo processo.
// é chamado quando ele perde a CPU por bloqueio ou término da fatia.
void so_atualiza_prioridade(int indice) {
    int usado = QUANTUM - quantum_restante;
    int fracao_usada = usado * ESCALA_PRIORIDADE / QUANTUM;

    processos[indice].prioridade = (processos[indice].prioridade + fracao_usada) / 2;
}

// altera o estado e mantém a fila de prontos consistente.
// depois, também vai contabilizar os tempos e as entradas nos estados.
void so_muda_estado(int indice, int novo_estado) {
    int estado_anterior = processos[indice].estado;

    if(estado_anterior == novo_estado) return;  // repetir o mesmo estado não representa uma nova transição

    // perdeu a CPU porque bloqueou ou porque foi preemptado.
    // calcula antes de o escalonador renovar quantum_restante para outro processo.
    if(estado_anterior == EXECUTANDO && (novo_estado == BLOQUEADO || novo_estado == PRONTO)) {
        so_atualiza_prioridade(indice);
    }

    // deixou de estar PRONTO, então sai da fila
    if(estado_anterior == PRONTO) {
        so_fila_remove(indice);
    }

    processos[indice].estado = novo_estado;

    // ficou PRONTO, então entra no final da fila
    if(novo_estado == PRONTO) {
        so_fila_insere(indice);
    }
}

// inicializa a tabela de processos e a fila de prontos, colocando o `init` como primeira entrada e prepara seu contexto para CPU começar a executar.
void init_processos(int *quadro_boot) {
    quantidade_prontos = 0;

    // inicializar a tabela com todas as entradas como DISPONIVEL
    for(int i = 0; i < MAX_PROCESSOS; i++) {
        so_muda_estado(i, DISPONIVEL);
    }

    processo_atual = -1;
    proximo_pid = 1;
    quantum_restante = 0;

    so_cria_processo((int)init); // criação do init coloca ele na primeira posição da tabela, indice 0
    so_escalona();  // seleciona o init e retira da fila de prontos

    copia_um_quadro(processos[processo_atual].quadro, quadro_boot);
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

// escolhe um índice da tabela entre os processos da fila.
// no round-robin, escolhe o primeiro PRONTO. por prioridade, escolhe o menor valor (se empatar, mantém a ordem da fila).
// retorna -1 se a fila estiver vazia.
int so_escolhe_pronto() {
    if(quantidade_prontos == 0) return -1;

    int escolhido = fila_prontos[0];
    if(ESCALONADOR == ESCALONADOR_PRIORIDADE) {
        for(int i = 1; i < quantidade_prontos; i++) {
            int candidato = fila_prontos[i];
            // usei o menor estrito porque assim preserva o desempate pela ordem na fila.
            if(processos[candidato].prioridade < processos[escolhido].prioridade) {
                escolhido = candidato;
            }
        }
    }

    return escolhido;
}

// mantém o atual enquanto estiver EXECUTANDO. quando precisa selecionar outro, usa a política configurada nas constantes.
// retorna o índice do processo mantido/escolhido, ou -1 se não ter nenhum processo para executar.
int so_escalona() {
    if(processo_atual != -1 && processos[processo_atual].estado == EXECUTANDO) return processo_atual;

    processo_atual = so_escolhe_pronto();
    if(processo_atual == -1) return -1;

    // a mudança do estado tira o escolhido da fila de prontos, mesmo quando ele não estava na primeira posição
    so_muda_estado(processo_atual, EXECUTANDO);
    quantum_restante = QUANTUM;

    return processo_atual;
}

// retorna se ainda tem processos vivos (PRONTO, BLOQUEADO ou EXECUTANDO).
// a ponte usa isso quando não tem processo PRONTO: só termina se todos morreram.
int so_tem_processos_vivos() {
    for(int i = 0; i < MAX_PROCESSOS; i++) {
        if(processos[i].estado != DISPONIVEL) return 1;
    }

    return 0;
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

    processos[pos_disp].prioridade = ESCALA_PRIORIDADE / 2;
    so_muda_estado(pos_disp, PRONTO);
    processos[pos_disp].motivo_bloqueio = SEM_BLOQUEIO;
    processos[pos_disp].pid_esperando = 0;
    processos[pos_disp].char_pendente = 0;
    return processos[pos_disp].pid;
}

// busca um processo vivo (ou seja, PRONTO, BLOQUEADO ou EXECUTANDO) pelo PID.
// retorna o índice na tabela, ou -1 se não encontrar.
int busca_processo(int pid) {
    for(int i = 0; i < MAX_PROCESSOS; i++) {
        if(processos[i].estado != DISPONIVEL && processos[i].pid == pid) return i;
    }

    return -1;
}

// bloqueia o processo atual até a morte do PID passado como argumento.
// retorna 0 se registrou a espera, ou -1 se a espera é inválida.
int so_espera_processo(int pid) {
    if(processo_atual == -1) return -1;

    int indice = busca_processo(pid);
    if(indice == -1 || indice == processo_atual) return -1;     // não pode esperar um processo inexistente nem a própria morte

    processos[processo_atual].motivo_bloqueio = ESPERA_PROCESSO;
    processos[processo_atual].pid_esperando = pid;
    so_muda_estado(processo_atual, BLOQUEADO);
    return 0;
}

// trata a espera e prepara a troca de processo.
// retorna -1 se a espera é inválida, 1 se preparou o quadro de outro processo e 2 se não há processo PRONTO.
int so_espera_e_escalona(int pid, int *quadro_temp) {
    salva_quadro(quadro_temp);  // guarda o contexto do chamador

    if(so_espera_processo(pid) == -1) return -1;    // espera inválida

    so_escalona();  // escolhe outro processo, já que o chamador deixou de estar EXECUTANDO

    if(restaura_quadro(quadro_temp)) return 1;  // preparou o contexto do novo escolhido

    return 2;   // chegou aqui, não tem processo PRONTO
}


// desbloqueia todos os processos que esperavam a morte do PID passado como argumento.
void so_desbloqueia_esperando(int pid) {
    for(int i = 0; i < MAX_PROCESSOS; i++) {
        if(processos[i].estado == BLOQUEADO && processos[i].motivo_bloqueio == ESPERA_PROCESSO && processos[i].pid_esperando == pid) {
            processos[i].quadro[0] = 0; // retorno de sucesso da syscall em r0
            processos[i].motivo_bloqueio = SEM_BLOQUEIO;
            processos[i].pid_esperando = 0;
            so_muda_estado(i, PRONTO);
        }
    }
}

// mata.
// mata liberando a entrada na tabela de processos, então um novo processo pode ocupar aquela entrada.
// retorna 0 se conseguiu matar, -1 se não matou por não achar pelo `pid` fornecido. 
int so_mata_processo(int pid) {
    int indice = busca_processo(pid);
    if(indice == -1) return -1;

    so_muda_estado(indice, DISPONIVEL);
    processos[indice].pid = 0;
    so_desbloqueia_esperando(pid);
    return 0;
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

// realiza a leitura ou bloqueia o processo por falta de entrada.
// é chamado pelo tratamento da syscall depois de salvar o quadro.
void so_le() {
    if(processo_atual == -1) return;

    if(console_tem_entrada()) {
        processos[processo_atual].quadro[0] = console_le();
        return;
    }

    processos[processo_atual].motivo_bloqueio = ESPERA_LEITURA;
    so_muda_estado(processo_atual, BLOQUEADO);
}

// salva o contexto, trata a leitura e prepara o processo que vai executar.
// retorna -1 se não tem chamador, 1 se preparou um quadro, ou 2 se não tem processo PRONTO.
int so_le_e_escalona(int *quadro_temp) {
    if(processo_atual == -1) return -1;

    salva_quadro(quadro_temp);
    so_le();

    so_escalona();

    if(restaura_quadro(quadro_temp)) return 1;

    return 2;
}

// escreve imediatamente ou registra a escrita pendente e bloqueia.
// chamado depois de salvar o contexto, para preparar o retorno no quadro do processo.
void so_escreve(int c) {
    if(processo_atual == -1) return;

    // consulta a disponibilidade uma vez, se pode escrever, o processo continua EXECUTANDO
    if(console_pode_escrever()) {
        console_escreve(c);
        processos[processo_atual].quadro[0] = 0; // sucesso da syscall: o rete vai restaurar esse valor em r0
        return;
    }

    // não escreve agora. guarda o caractere para so_trata_pendencias realizar a operação depois
    processos[processo_atual].char_pendente = c;
    processos[processo_atual].motivo_bloqueio = ESPERA_ESCRITA;
    so_muda_estado(processo_atual, BLOQUEADO);  // o escalonador deixa de selecionar esse processo
}

// salva o contexto, trata a escrita e prepara quem vai executar.
// retorna -1 se não tem chamador, 1 se preparou um quadro, ou 2 se não tem processo PRONTO.
// esses retornos orientam a ponte em asm, o retorno de sucesso da syscall fica em quadro[0].
int so_escreve_e_escalona(int c, int *quadro_temp) {
    if(processo_atual == -1) return -1;

    salva_quadro(quadro_temp); // guarda o contexto antes de so_escreve alterar o r0 salvo
    so_escreve(c); // escreve e prepara retorno 0, ou registra a pendência e bloqueia
    so_escalona(); // mantém o chamador se está EXECUTANDO. se bloqueou, escolhe outro

    // copia o quadro escolhido, mesmo se for do próprio chamador, agora com o retorno da escrita
    if(restaura_quadro(quadro_temp)) return 1;

    return 2; // sem processo PRONTO, a ponte vai verificar se deve ficar ociosa ou terminar
}


// completa leituras e escritas pendentes quando o console permite cada operação.
// realiza a E/S e prepara o retorno da syscall antes de desbloquear o processo.
void so_trata_pendencias() {
    for(int i = 0; i < MAX_PROCESSOS; i++) {
        // consulta a entrada para cada leitor, pois outro processo pode ter consumido o último caractere
        if(processos[i].estado == BLOQUEADO && processos[i].motivo_bloqueio == ESPERA_LEITURA && console_tem_entrada()) {
            processos[i].quadro[0] = console_le(); // o caractere será devolvido em r0 quando esse processo retomar
            processos[i].motivo_bloqueio = SEM_BLOQUEIO;
            so_muda_estado(i, PRONTO);  // a leitura já terminou. o escalonador pode escolher esse processo
        }
        // só completa uma escrita bloqueada se o console estiver pronto para receber o caractere
        if(processos[i].estado == BLOQUEADO && processos[i].motivo_bloqueio == ESPERA_ESCRITA && console_pode_escrever()) {
            console_escreve(processos[i].char_pendente); // usa o caractere guardado quando a syscall bloqueou
            processos[i].quadro[0] = 0; // prepara o retorno de sucesso em r0
            processos[i].char_pendente = 0; // limpa a pendência que acabou de ser atendida
            processos[i].motivo_bloqueio = SEM_BLOQUEIO;
            so_muda_estado(i, PRONTO);  // só pode retomar depois que a escrita foi realizada
        }
    }
}

// trata a chegada de entrada depois que a BIOS preencheu o buffer.
// retorna 1 se preparou um quadro, ou 2 se não tem processo PRONTO.
int so_console_e_escalona(int *quadro_temp) {
    salva_quadro(quadro_temp); // guarda o interrompido. se a CPU estava ociosa, processo_atual é -1
    so_trata_pendencias(); // completa a E/S pendente que for possível e coloca os processos atendidos em PRONTO
    so_escalona(); // mantém o atual EXECUTANDO ou escolhe um outro processo PRONTO

    if(restaura_quadro(quadro_temp)) return 1;

    return 2;
}

// atende uma interrupção do relógio e desconta uma unidade do quantum.
// quando a fatia acaba, devolve o atual ao final da fila de prontos.
// retorna 1 se preparou um quadro para executar, ou 2 se não tem processo PRONTO.
int so_relogio_e_escalona(int *quadro_temp) {
    salva_quadro(quadro_temp); // preserva o contexto, se tava ocioso, não copia

    // só desconta quantum quando existe um processo executando
    if(processo_atual != -1 && processos[processo_atual].estado == EXECUTANDO) quantum_restante--;

    // verifica periodicamente se alguma operação pendente pode ser completada
    so_trata_pendencias();

    // o atual esgotou sua fatia. mudar para PRONTO coloca ele no final da fila de prontos
    if(processo_atual != -1 && processos[processo_atual].estado == EXECUTANDO && quantum_restante == 0) {
        so_muda_estado(processo_atual, PRONTO);
    }

    // mantém o atual se ainda tem quantum, ou escolhe o primeiro pronto
    so_escalona();

    if(restaura_quadro(quadro_temp)) return 1;

    return 2; // a ponte deve entrar no caminho ocioso ou encerrar
}
