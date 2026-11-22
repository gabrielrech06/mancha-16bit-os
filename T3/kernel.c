// escalonamento, bloqueio e métricas, tudo reaproveitado do T2
#include "tempo.h"
#include "memoria_processo.h"
#include "programas.h"
#include "quadros.h"

// constantes
#define MAX_PROCESSOS 16 // cada posição tem um setor de troca, em uma trilha de 18 setores da face 1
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

#define NUM_INTERRUPCOES 16
#define INT_PROTECAO 1
#define INT_PAGINA_AUSENTE 5
#define INT_SYSCALL 7
#define INT_CONSOLE 8
#define INT_RELOGIO 10
#define NUM_ESTADOS 4    // usar PRONTO, BLOQUEADO e EXECUTANDO diretamente como índices
#define MAX_REGISTROS 64 // capacidade do histórico de processos criados durante a execução
#define SR_SUPERVISOR 0x8000 // bit S do sr salvo no quadro de contexto


// mantém as métricas de um processo, inclusive depois que ele morrer.
struct MetricasProcesso {
    int pid;        // identifica a quem pertence este registro
    int terminou;   // indica se o processo já morreu
    int preempcoes; // número de preempcoes que esse processo sofreu
    int faltas_atendidas; // quantas faltas de código terminaram com a página carregada
    struct Tempo criacao; // instante da criação
    struct Tempo termino; // instante da morte, válido quando terminou == 1
    int entradas_estado[NUM_ESTADOS];       // quantas vezes entrou em cada estado
    struct Tempo tempo_estado[NUM_ESTADOS]; // tempo acumulado em cada estado
    struct Tempo inicio_estado; // início da permanência atual no estado, usado para calcular sua duração na próxima mudança
    int aguardando_resposta;     // 1 se desbloqueou e ainda espera voltar a executar, 0 quando não tem essa espera pendente
    struct Tempo desbloqueio;   // instante em que desbloqueou, a partir do qual medimos a espera pela CPU
    struct Tempo soma_respostas; // soma dos tempos entre desbloquear e voltar a executar, usada no cálculo da média
    int quantidade_respostas;   // quantidade de esperas já concluídas, é o divisor da média de resposta
};


// struct de um processo
struct Processo {
    int pid;                // identificador do processo
    int estado;             // estado atual da entrada na tabela (DISPONIVEL, PRONTO, BLOQUEADO ou EXECUTANDO)
    int quadro[16];         // guarda as palavras que `rete` restaura (r0-ip, depois sr-dl. o sp fica em quadro[6], ip quadro[7])
    int tabela_paginas[ENTRADAS_TABELA_PAGINAS]; // o `pt` aponta para essa tabela na memória do kernel
    int id_programa;        // identifica no catálogo de qual setor começa o binário desse processo
    int paginas_codigo;     // tamanho do código, usado para validar faltas e liberar as páginas presentes
    int prioridade;         // valor na escala de 1000. quanto menor, maior a prioridade para executar
    int motivo_bloqueio;    // motivo do bloqueio, logo, o que o processo precisa para voltar a PRONTO
    int pid_esperando;      // PID do processo que está se esperando a morte
    int char_pendente;      // caractere pendente para escrita
    int indice_metricas;    // posição do registro desse processo no histórico de métricas do processo
};

int processo_atual = -1; // guardaum  índice da tabela, uso do -1 para indicar que nenhum processo está em execução
int fila_prontos[MAX_PROCESSOS]; // índices dos processos prontos, na ordem de execução
int quantidade_prontos = 0; // quantidade de posições ocupadas na fila de prontos
int proximo_pid = 1;    // contador para ter identificadores únicos
int quantum_restante = 0; // interrupções restantes da fatia do processo atual


struct Processo processos[MAX_PROCESSOS]; // o vetor/tabela de processos


struct Tempo tempo_intervalos;  // tempo correspondente aos intervalos completos já contabilizados.
struct Tempo duracao_intervalo; // duração de um intervalo do relógio, na representação de Tempo.
struct Tempo tempo_ocioso;  // soma dos períodos em que todos os processos vivos estavam bloqueados.
struct Tempo inicio_ocioso; // instante em que começou o período ocioso atual.
int interrupcoes[NUM_INTERRUPCOES]; // quantidade de atendimentos de cada vetor.
struct Tempo tempo_total; // tempo total do SO, fixado no instante da morte do init


int ultimo_contador = 0;    // última leitura do contador do dispositivo
int virada_antecipada = 0;  // já contamos um reinício cuja interrupção ainda não foi atendida
int total_processos_criados = 0; // inclui o init e conta somente criações bem-sucedidas
int total_preempcoes = 0;   // quantas vezes um processo perdeu sua fatia por esgotar o quantum
int sistema_ocioso = 0;     // indica se estamos dentro de um periodo ocioso
int so_encerrado = 0;     // indica que as métricas finais já foram fechadas

struct MetricasProcesso metricas_processos[MAX_REGISTROS];
int quantidade_registros = 0; // quantidade de registros ocupados no histórico

int so_cria_processo(int id_programa);
int so_mata_processo(int pid);
int so_escalona();
int so_tem_processos_vivos();

// acesso ao console para o C do kernel, executado em modo supervisor!
int console_tem_entrada(); // quantidade de caracteres disponíveis no buffer da BIOS
int console_le(); // retira um caractere, deve ser chamado só quando tem entrada
int console_pode_escrever(); // diferente de 0 se o console aceita um caractere de saída
void console_escreve(int c); // escreve um caractere no console
void console_imprime(char *texto);
void console_imprime_int(int valor);
void console_imprime_hex(int valor);

// acesso ao relógio pelo kernel, implementado em ponte.asm.
int relogio_intervalo(); // instruções por intervalo: INTERVALO_RELOGIO na ponte, atualmente 20000
int relogio_contador();  // instruções dentro do intervalo atual


// inicializa a contagem do tempo. deve ser chamado com o relógio ainda parado e zerado.
void so_tempo_init() {
    int intervalo = relogio_intervalo();
    tempo_zera(&tempo_intervalos);

    // o período do dispositivo pode ser diferente da base usada para representar tempos.
    duracao_intervalo.alto = intervalo / BASE_TEMPO;
    duracao_intervalo.baixo = intervalo % BASE_TEMPO;

    ultimo_contador = 0;
    virada_antecipada = 0;
}

// consulta o tempo acumulado em instruções e grava em `agora`.
void so_tempo_agora(struct Tempo *agora) {
    int contador = relogio_contador();
    struct Tempo parcial;

    // o contador ficou menor: passou pelo limite e reiniciou.
    // contamos esse intervalo agora, mesmo que sua interrupção esteja pendente.
    if(contador < ultimo_contador) {
        tempo_soma(&tempo_intervalos, &duracao_intervalo, &tempo_intervalos);
        virada_antecipada = 1;
    }

    ultimo_contador = contador;

    // representa também as instruções decorridas dentro do intervalo atual.
    parcial.alto = contador / BASE_TEMPO;
    parcial.baixo = contador % BASE_TEMPO;

    tempo_soma(&tempo_intervalos, &parcial, agora);
}

// contabiliza uma interrupção do relógio, uma vez por atendimento.
void so_tempo_tique() {
    int contador = relogio_contador();

    // se uma consulta já percebeu o reinício, esse intervalo já foi somado.
    if(!virada_antecipada) tempo_soma(&tempo_intervalos, &duracao_intervalo, &tempo_intervalos);

    // começa a acompanhar as próximas leituras a partir do intervalo atual.
    ultimo_contador = contador;
    virada_antecipada = 0;
}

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

// acompanha o início e o fim dos períodos em que todos os processos vivos estão bloqueados.
void so_atualiza_ociosidade() {
    if(so_encerrado) return;

    int tem_executando = processo_atual != -1 && processos[processo_atual].estado == EXECUTANDO;
    int deve_ficar_ocioso = !tem_executando && quantidade_prontos == 0 && so_tem_processos_vivos();

    struct Tempo agora;
    struct Tempo duracao;

    // continua na mesma situação. mantém o início original do período.
    if(deve_ficar_ocioso == sistema_ocioso) return;

    so_tempo_agora(&agora);

    if(deve_ficar_ocioso) {
        // todos ficaram bloqueados: guarda quando começou a ociosidade.
        tempo_copia(&agora, &inicio_ocioso);
    }
    else {
        // terminou o período ocioso: calcula sua duração e soma ao total.
        tempo_subtrai(&agora, &inicio_ocioso, &duracao);
        tempo_soma(&tempo_ocioso, &duracao, &tempo_ocioso);
    }

    sistema_ocioso = deve_ficar_ocioso;
}

// fixa as métricas no instante da morte do init.
// fecha os períodos dos processos que ainda estavam vivos.
void so_metricas_finaliza(struct Tempo *fim) {
    if(so_encerrado) return;
    so_encerrado = 1;
    tempo_copia(fim, &tempo_total);

    struct Tempo duracao;

    for(int i = 0; i < MAX_PROCESSOS; i++) {
        if(processos[i].estado == DISPONIVEL) continue;

        int registro = processos[i].indice_metricas;
        struct MetricasProcesso *m = &metricas_processos[registro];

        // o init já teve seu último estado contabilizado antes desta chamada.
        if(m->terminou) continue;

        int estado = processos[i].estado;

        // fecha a permanência no estado atual até o encerramento do SO.
        tempo_subtrai(fim, &m->inicio_estado, &duracao);
        tempo_soma(&m->tempo_estado[estado], &duracao, &m->tempo_estado[estado]);

        tempo_copia(fim, &m->inicio_estado);
    }

    // se o SO estava ocioso, fecha também esse período.
    if(sistema_ocioso) {
        tempo_subtrai(fim, &inicio_ocioso, &duracao);
        tempo_soma(&tempo_ocioso, &duracao, &tempo_ocioso);
        sistema_ocioso = 0;
    }
}

// registra o tempo do estado anterior e a entrada no novo estado.
// quando o novo estado é DISPONIVEL, registra a morte do processo.
void so_metricas_estado(int indice, int estado_anterior, int novo_estado) {
    int registro = processos[indice].indice_metricas;
    if(registro == -1) return; // entrada ainda sem registro de histórico associado

    struct MetricasProcesso *m = &metricas_processos[registro];
    struct Tempo agora;
    struct Tempo duracao;

    // a primeira entrada em PRONTO começa no instante registrado na criação.
    if(estado_anterior == DISPONIVEL) {
        tempo_copia(&m->criacao, &agora);
    }
    else {
        // fecha a permanência no estado anterior e acumula sua duração.
        so_tempo_agora(&agora);
        tempo_subtrai(&agora, &m->inicio_estado, &duracao);
        tempo_soma(&m->tempo_estado[estado_anterior], &duracao, &m->tempo_estado[estado_anterior]);
    }

    // desbloqueou: começa a medir quanto espera até voltar a executar.
    if(estado_anterior == BLOQUEADO && novo_estado == PRONTO) {
        tempo_copia(&agora, &m->desbloqueio);
        m->aguardando_resposta = 1;
    }

    // voltou a executar após desbloquear: conclui uma amostra de resposta.
    if(estado_anterior == PRONTO && novo_estado == EXECUTANDO && m->aguardando_resposta) {
        tempo_subtrai(&agora, &m->desbloqueio, &duracao);
        tempo_soma(&m->soma_respostas, &duracao, &m->soma_respostas);

        m->quantidade_respostas++;
        m->aguardando_resposta = 0;
    }

    if(novo_estado == DISPONIVEL) {
        // terminou: guarda o instante para calcular o tempo de retorno.
        m->terminou = 1;
        tempo_copia(&agora, &m->termino);
        m->aguardando_resposta = 0;

        // o init tem PID 1, e sua morte define o instante final do SO.
        if(m->pid == 1) so_metricas_finaliza(&agora);
    }
    else {
        // conta a entrada e começa a medir a permanência no novo estado.
        m->entradas_estado[novo_estado]++;
        tempo_copia(&agora, &m->inicio_estado);
    }
}

// registra as métricas da mudança, altera o estado e mantém a fila de prontos consistente.
// também atualiza a prioridade quando o processo perde a CPU e acompanha a ociosidade.
void so_muda_estado(int indice, int novo_estado) {
    int estado_anterior = processos[indice].estado;

    if(estado_anterior == novo_estado) return;  // repetir o mesmo estado não representa uma nova transição

    so_metricas_estado(indice, estado_anterior, novo_estado);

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

    // quem perde a CPU pode ter os dados substituídos, quem entra precisa da pilha residente
    if(estado_anterior == EXECUTANDO) quadros_protege_dados(0);
    if(novo_estado == EXECUTANDO) quadros_protege_dados(processos[indice].pid);

    // ficou PRONTO, então entra no final da fila
    if(novo_estado == PRONTO) {
        so_fila_insere(indice);
    }

    so_atualiza_ociosidade();
}

// zera os contadores antes da criação do init.
void so_metricas_init() {
    total_processos_criados = 0;
    total_preempcoes = 0;
    sistema_ocioso = 0;
    tempo_zera(&tempo_ocioso);
    tempo_zera(&inicio_ocioso);
    for(int i = 0; i < NUM_INTERRUPCOES; i++) interrupcoes[i] = 0;
    quantidade_registros = 0;
    so_encerrado = 0;
    tempo_zera(&tempo_total);
}

// registra uma interrupção atendida pelo SO.
// o número identifica o vetor, não o número da syscall.
void so_conta_interrupcao(int numero) {
    interrupcoes[numero]++;
}

// prepara a memória antes de ligar o relógio. ao reiniciar a CPU, a RAM pode ter dados da execução anterior.
int so_inicializa_memoria(int primeiro_livre) {
    if(quadros_inicializa(primeiro_livre) != 0) return -1;
    memoria_inicializa_catalogo();

    for(int i = 0; i < MAX_PROCESSOS; i++) {
        processos[i].estado = DISPONIVEL;
        processos[i].indice_metricas = -1;
        processos[i].paginas_codigo = 0;
        for(int j = 0; j < ENTRADAS_TABELA_PAGINAS; j++) {
            processos[i].tabela_paginas[j] = 0;
        }
    }

    return 0;
}

// cria o init pelo mesmo caminho da syscall e prepara o quadro que o primeiro rete vai ler.
int init_processos(int *quadro_boot) {
    so_metricas_init();
    quantidade_prontos = 0;
    processo_atual = -1;
    proximo_pid = 1;
    quantum_restante = 0;

    if(so_cria_processo(PROGRAMA_INIT) == -1) return -1;
    so_escalona();  // seleciona o init e retira da fila de prontos

    copia_um_quadro(processos[processo_atual].quadro, quadro_boot);
    return 0;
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

    while(!so_encerrado) {
        processo_atual = so_escolhe_pronto();
        if(processo_atual == -1) return -1;

        struct Processo *p = &processos[processo_atual];
        // o índice da tabela identifica o setor de troca. o processo só executa depois de recuperar os dados
        if(memoria_restaura_dados(p->pid, processo_atual, p->tabela_paginas) == 0) {
            so_muda_estado(processo_atual, EXECUTANDO);
            quantum_restante = QUANTUM;
            return processo_atual;
        }

        console_imprime("T3: falha ao restaurar dados pid=");
        console_imprime_int(p->pid);
        console_escreve('\n');
        so_mata_processo(p->pid); // tira o processo da fila e tenta o próximo
    }

    processo_atual = -1;
    return -1;
}

// retorna se ainda tem processos vivos (PRONTO, BLOQUEADO ou EXECUTANDO).
// a ponte usa isso quando não tem processo PRONTO: só termina se todos morreram.
int so_tem_processos_vivos() {
    for(int i = 0; i < MAX_PROCESSOS; i++) {
        if(processos[i].estado != DISPONIVEL) return 1;
    }

    return 0;
}

// reserva e inicializa um registro permanente no histórico.
// retorna seu índice, ou -1 se o histórico estiver cheio.
int so_metricas_cria(int pid) {
    if(quantidade_registros >= MAX_REGISTROS) return -1;

    int indice = quantidade_registros;
    struct MetricasProcesso *m = &metricas_processos[indice];

    // identifica o processo e inicializa seus contadores
    m->pid = pid;
    m->terminou = 0;
    m->preempcoes = 0;
    m->faltas_atendidas = 0;
    m->aguardando_resposta = 0;
    m->quantidade_respostas = 0;

    // ainda não morreu nem passou por uma espera após desbloquear
    tempo_zera(&m->termino);
    tempo_zera(&m->desbloqueio);
    tempo_zera(&m->soma_respostas);

    // começa sem entradas ou tempo acumulado nos estados
    for(int i = 0; i < NUM_ESTADOS; i++) {
        m->entradas_estado[i] = 0;
        tempo_zera(&m->tempo_estado[i]);
    }

    // registra a criação e prepara a referência para medir o primeiro estado.
    so_tempo_agora(&m->criacao);
    tempo_copia(&m->criacao, &m->inicio_estado);

    quantidade_registros++;
    return indice;
}

// cria um processo a partir do ID do programa no disco. só coloca na fila após preparar os dados e o contexto.
// retorna o PID do novo processo ou -1 se a criação falhar.
int so_cria_processo(int id_programa) {
    int pos_disp;

    // busca por uma posição disponivel
    for(pos_disp = 0; pos_disp < MAX_PROCESSOS; pos_disp++) {
        if(processos[pos_disp].estado == DISPONIVEL) break;
    }
    if(pos_disp == MAX_PROCESSOS || quantidade_registros >= MAX_REGISTROS) return -1;

    struct Processo *p = &processos[pos_disp];
    // se não puder montar a memória inicial, deixa a entrada DISPONIVEL e não consome um PID
    int paginas_codigo = memoria_prepara_processo(id_programa, proximo_pid, pos_disp, p->tabela_paginas, p->quadro);
    if(paginas_codigo == -1) return -1;

    // tem espaço no histórico, conferido antes de preparar a memória com interrupções desabilitadas
    p->indice_metricas = so_metricas_cria(proximo_pid);
    p->id_programa = id_programa;
    p->paginas_codigo = paginas_codigo;
    p->pid = proximo_pid;
    proximo_pid = proximo_pid + 1;

    p->prioridade = ESCALA_PRIORIDADE / 2;
    p->motivo_bloqueio = SEM_BLOQUEIO;
    p->pid_esperando = 0;
    p->char_pendente = 0;
    so_muda_estado(pos_disp, PRONTO);
    total_processos_criados++;
    return p->pid;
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

// termina o processo, devolve os quadros físicos e deixa a entrada pronta para reutilização.
// retorna 0 se conseguiu matar, -1 se não matou por não achar pelo `pid` fornecido.
int so_mata_processo(int pid) {
    int indice = busca_processo(pid);
    if(indice == -1) return -1;

    struct Processo *p = &processos[indice];
    so_muda_estado(indice, DISPONIVEL); // fecha as métricas e tira da fila, se estava pronto
    memoria_libera_processo(p->tabela_paginas, p->paginas_codigo);
    p->paginas_codigo = 0;
    p->pid = 0;
    if(!so_encerrado) so_desbloqueia_esperando(pid);    // depois da morte do init, o SO encerra sem retomar os processos esperando
    return 0;
}

// trata a morte e decide se deve continuar, trocar de processo ou parar.
// usado para a decisão depois de chamar a syscall SO_MATA_PROC.
// retorna:
//      - -1 se não achou o PID para matar
//      - 0 se morreu outro processo e o atual continua executando
//      - 1 se o atual morreu e o quadro de outro processo já está pronto para o `rete`
//      - 2 se o processo atual morreu e não tem processo PRONTO na tabela de processos
//      - 3 se o init morreu e o SO deve encerrar
int so_mata_e_escalona(int pid, int *quadro_temp) {
    int anterior;
    int matou;

    anterior = processo_atual;
    salva_quadro(quadro_temp);

    matou = so_mata_processo(pid);
    // não achou o processo para matar, BIOS devolve erro ao que chamou
    if(matou == -1) return -1;

    if(so_encerrado) return 3;  // a ponte recebe 3 e encerra, sem colocar outro processo para executar

    so_escalona();
    // se o so_escalona nao alterou `processo_atual`, significa que foi outro processo que morreu, o mesmo processo deve continuar em execução
    if(processo_atual == anterior) return 0;
    // o atual morreu, se outro processo foi escolhido, copia o quadro dele para o `rete`
    if(restaura_quadro(quadro_temp)) return 1;
    // chegou aqui, então `restaura_quadro` retornou 0, então o processo atual morreu e não tem processo PRONTO na tabela de processos
    return 2;
}

// diagnostica uma exceção que não pode ser resolvida e segue o caminho de morte do processo.
// usa os mesmos retornos da morte de um processo, -1 indica falha do próprio SO.
int so_excecao_e_escalona(int vetor, int *quadro_temp) {
    so_conta_interrupcao(vetor);

    // o sr da CPU já está em modo supervisor, o sr salvo é o que identifica quem falhou
    int falha_so = (quadro_temp[8] & SR_SUPERVISOR) != 0 || processo_atual == -1;
    int pid = -1;
    if(!falha_so) pid = processos[processo_atual].pid;

    console_imprime("T3: excecao ");
    console_imprime_int(vetor);
    if(vetor == INT_PROTECAO) console_imprime(" (protecao de escrita)");
    if(vetor == INT_PAGINA_AUSENTE) console_imprime(" (pagina ausente)");
    if(falha_so) console_imprime(" no SO");
    else {
        console_imprime(" pid=");
        console_imprime_int(pid);
    }

    // numa falta de dados, o ip salvo já foi avançado durante a busca da instrução
    console_imprime(" ip salvo=0x");
    console_imprime_hex(quadro_temp[7]);
    console_escreve('\n');

    if(falha_so) return -1;
    return so_mata_e_escalona(pid, quadro_temp);
}

// só uma falta na busca de código pode ser atendida, dados e pilha já tem seu espaço fixo.
// a ponte lê a origem, o endereço faltante e o início da instrução dos registradores do vetor 5.
int so_pagina_ausente(int *quadro_temp, int busca_codigo, int endereco, int ip_inicio) {
    if(busca_codigo && processo_atual != -1 && (quadro_temp[8] & SR_SUPERVISOR) == 0) {
        struct Processo *p = &processos[processo_atual];
        int pagina = (endereco >> 9) & 0x7F; // os 7 bits mais altos do endereço virtual
        int pagina_inicio = (ip_inicio >> 9) & 0x7F;
        int *preservada = &p->tabela_paginas[pagina_inicio]; // protege o opcode se a instrução cruzar a borda da página

        if(pagina < p->paginas_codigo &&
           memoria_carrega_pagina_codigo(p->id_programa, p->pid, pagina, p->tabela_paginas, preservada) == 0) {
            so_conta_interrupcao(INT_PAGINA_AUSENTE);
            // o vetor 5 também conta erros. no histórico, só entra a falta que conseguimos resolver.
            metricas_processos[p->indice_metricas].faltas_atendidas++;
            // se faltou uma palavra extra, recomeça pelo opcode e busca a instrução inteira de novo
            quadro_temp[7] = ip_inicio;
            return 1; // retoma o mesmo processo com a tabela agora atualizada
        }
    }

    // inclui faltas de dados, código fora do binário e falhas na alocação ou na leitura do disco
    return so_excecao_e_escalona(INT_PAGINA_AUSENTE, quadro_temp);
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
    so_conta_interrupcao(INT_CONSOLE);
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
    so_conta_interrupcao(INT_RELOGIO);
    salva_quadro(quadro_temp); // preserva o contexto, se tava ocioso, não copia
    quadros_envelhece(); // registra os acessos desde o último tique antes de escalonar outro processo

    // só desconta quantum quando existe um processo executando
    if(processo_atual != -1 && processos[processo_atual].estado == EXECUTANDO) quantum_restante--;

    // verifica periodicamente se alguma operação pendente pode ser completada
    so_trata_pendencias();

    // o atual esgotou sua fatia. mudar para PRONTO coloca ele no final da fila de prontos
    if(processo_atual != -1 && processos[processo_atual].estado == EXECUTANDO && quantum_restante == 0) {
        total_preempcoes++;

        // registra também qual processo sofreu essa preempção
        int registro = processos[processo_atual].indice_metricas;
        metricas_processos[registro].preempcoes++;

        so_muda_estado(processo_atual, PRONTO);
    }

    // mantém o atual se ainda tem quantum, ou escolhe o primeiro pronto
    so_escalona();

    if(restaura_quadro(quadro_temp)) return 1;

    return 2; // a ponte deve entrar no caminho ocioso ou encerrar
}

// escreve o tempo completo sem tentar convertê-lo para um único int.
// quando alto existe, baixo precisa ocupar quatro dígitos, ex, [12, 34] vira 120034.
void so_imprime_tempo(struct Tempo *tempo) {
    if(tempo->alto != 0) {
        console_imprime_int(tempo->alto);
        if(tempo->baixo < 1000) console_escreve('0');
        if(tempo->baixo < 100) console_escreve('0');
        if(tempo->baixo < 10) console_escreve('0');
    }
    console_imprime_int(tempo->baixo);
}

// escreve uma identificação seguida de um contador inteiro.
void so_imprime_contador(char *nome, int valor) {
    console_imprime(nome);
    console_imprime_int(valor);
}

// escreve uma identificação seguida de um tempo em instruções.
void so_imprime_duracao(char *nome, struct Tempo *tempo) {
    console_imprime(nome);
    so_imprime_tempo(tempo);
}

// apresenta as entradas e o tempo acumulado em um dos estados do processo.
void so_imprime_estado(struct MetricasProcesso *m, int estado, char *nome) {
    console_imprime(nome);
    so_imprime_contador(": entradas=", m->entradas_estado[estado]);
    so_imprime_duracao(" tempo=", &m->tempo_estado[estado]);
    console_imprime("\n");
}

// apresenta um registro do histórico de métricas de um processo
void so_imprime_processo(struct MetricasProcesso *m) {
    struct Tempo retorno;
    struct Tempo media;

    so_imprime_contador("\nPID=", m->pid);
    if(m->terminou) console_imprime(" terminado\n");
    else console_imprime(" ativo ao encerrar\n");

    so_imprime_duracao("  criacao=", &m->criacao);
    if(m->terminou) {
        so_imprime_duracao(" termino=", &m->termino);
        tempo_subtrai(&m->termino, &m->criacao, &retorno);
        so_imprime_duracao(" retorno=", &retorno);
    }
    else {
        console_imprime(" termino=- retorno=-");
    }

    so_imprime_contador("\n  preempcoes=", m->preempcoes);
    so_imprime_contador(" faltas_atendidas=", m->faltas_atendidas);
    console_imprime("\n");
    so_imprime_estado(m, PRONTO, "  pronto");
    so_imprime_estado(m, BLOQUEADO, "  bloqueado");
    so_imprime_estado(m, EXECUTANDO, "  executando");

    console_imprime("  resposta_media=");
    if(m->quantidade_respostas == 0) {
        // não houve espera completa entre desbloquear e voltar a executar.
        console_imprime("- (sem amostras)");
    }
    else {
        tempo_divide(&m->soma_respostas, m->quantidade_respostas, &media);
        so_imprime_tempo(&media);
    }
    so_imprime_contador(" amostras=", m->quantidade_respostas);
    console_imprime("\n");
}

// chamada pela ponte depois de desligar o relógio e antes do halt.
// apresenta somente os dados já fechados no instante da morte do init.
void so_metricas_imprime() {
    if(!so_encerrado) return;

    // soma pelo histórico para incluir também os processos que já devolveram a entrada da tabela
    int total_faltas_atendidas = 0;
    for(int i = 0; i < quantidade_registros; i++) {
        total_faltas_atendidas = total_faltas_atendidas + metricas_processos[i].faltas_atendidas;
    }

    console_imprime("\n=============== METRICAS DO SO ===============\n");
    console_imprime("escalonador=");
    if(ESCALONADOR == ESCALONADOR_ROUND_ROBIN) console_imprime("round-robin");
    else console_imprime("prioridade");

    so_imprime_contador(" quantum=", QUANTUM);
    so_imprime_contador(" intervalo=", relogio_intervalo());
    console_imprime("\nsubstituicao=");
    console_imprime(quadros_nome_substituicao());
    so_imprime_contador(" quadros_usuario=", quadros_capacidade_usuario());
    console_imprime("\ntempos em instrucoes; media de resposta truncada\n");
    so_imprime_contador("processos_criados=", total_processos_criados);
    so_imprime_contador(" preempcoes=", total_preempcoes);
    so_imprime_contador(" faltas_atendidas=", total_faltas_atendidas);
    so_imprime_duracao("\ntempo_total=", &tempo_total);
    so_imprime_duracao(" tempo_ocioso=", &tempo_ocioso);

    console_imprime("\ninterrupcoes por vetor:\n");
    for(int i = 0; i < NUM_INTERRUPCOES; i++) {
        so_imprime_contador("  vetor=", i);
        so_imprime_contador(" quantidade=", interrupcoes[i]);
        console_imprime("\n");
    }

    console_imprime("historico dos processos:\n");
    for(int i = 0; i < quantidade_registros; i++) {
        so_imprime_processo(&metricas_processos[i]);
    }
    console_imprime("=============== FIM DAS METRICAS ===============\n");
}
