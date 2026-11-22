#include "quadros.h"
#include "memoria_processo.h"
#include "disco.h"

// mapa da memória física (cada quadro tem 512 bytes):
//
// quadros                         destino
// 0 até primeiro_livre - 1        BIOS, vetor de interrupções e kernel
// primeiro_livre até 103          podem ser usados por processos
// 104 a 111 (0xD000 a 0xDFFF)     pilha do núcleo, cresce para baixo a partir de 0xE000
// 112 a 119 (0xE000 a 0xEFFF)     pilha de interrupções, cresce para baixo a partir de 0xF000
// 120 a 127 (0xF000 a 0xFFFF)     podem ser usados por processos
// 128 a 2047 (acima de 0xFFFF)    reservados nessa etapa, fora do alcance direto do disco
//
// primeiro_livre depende do tamanho da imagem do SO. se terminar no meio de um quadro, começamos pelo seguinte

#define QUADRO_RESERVADO 0
#define QUADRO_LIVRE 1
#define QUADRO_EM_USO 2

// reservamos 4 KiB para cada uma das duas pilhas do SO
#define INICIO_QUADROS_PILHAS 104
#define FIM_QUADROS_PILHAS 120 // primeiro quadro depois das duas pilhas

// a BIOS de disco só recebe 16 bits de endereço.
// só os quadros 0 a 127 podem receber um setor diretamente, embora a MMU enxergue toda a memória física.
#define LIMITE_QUADROS_DISCO 128

// limite artificial para os experimentos, 0 usa todos os quadros que sobram para processos.
// um valor positivo limita o total depois de descontar a imagem do SO e as pilhas.
#define LIMITE_QUADROS_USUARIO 0

#define SUBSTITUICAO_FIFO 0
#define SUBSTITUICAO_LRU 1
#define POLITICA_SUBSTITUICAO SUBSTITUICAO_LRU // trocar a constante aqui para escolher a substituição
#define BIT_ACESSO_PAGINA 0x2000 // a CPU liga esse bit na entrada da página ao acessá-la

// o índice é o número do quadro. o endereço do primeiro byte é quadro * TAM_QUADRO.
char estado_quadros[TOTAL_QUADROS];

// uma entrada por quadro que o disco pode endereçar, o caminho inverso ao da tabela de páginas.
struct DonoQuadro {
    int pid;      // processo que reservou o quadro, zero se não tem dono
    int *entrada; // posição exata que aponta para o quadro na tabela de páginas do processo
    int setor_troca; // posição no disco para dados e pilha, ou SEM_SETOR_TROCA
    char idade; // histórico dos últimos 8 tiques. no mcc, char é sem sinal (0 a 255)
};

struct DonoQuadro donos_quadros[LIMITE_QUADROS_DISCO];

// a fila guarda os quadros em uso na ordem de reserva. cada nova ocupação entra no final.
int fila_quadros[LIMITE_QUADROS_DISCO];
int quantidade_quadros_fila;
int capacidade_quadros_usuario; // total escolhido no boot, contando livres e ocupados
int pid_dados_protegidos; // o PID em execução precisa dos dados e da pilha na RAM

int quadros_inicializa(int primeiro_livre) {
    quantidade_quadros_fila = 0;
    capacidade_quadros_usuario = 0;
    pid_dados_protegidos = 0;

    // começa com tudo RESERVADO, assim um limite inválido não deixa quadros disponíveis
    for(int i = 0; i < TOTAL_QUADROS; i++) {
        estado_quadros[i] = QUADRO_RESERVADO;
    }
    // um reinício da CPU pode encontrar a RAM da execução anterior
    for(int i = 0; i < LIMITE_QUADROS_DISCO; i++) {
        donos_quadros[i].pid = 0;
        donos_quadros[i].entrada = 0;
        donos_quadros[i].setor_troca = SEM_SETOR_TROCA;
        donos_quadros[i].idade = 0;
    }

    // o quadro 0 tem o vetor de interrupções e a imagem do SO deve acabar antes das pilhas
    if(primeiro_livre < 1 || primeiro_livre > INICIO_QUADROS_PILHAS) return -1;
    if(LIMITE_QUADROS_USUARIO < 0) return -1;

    // libera os primeiros quadros elegíveis, pulando o espaço reservado às duas pilhas
    for(int i = primeiro_livre; i < LIMITE_QUADROS_DISCO; i++) {
        if(i >= INICIO_QUADROS_PILHAS && i < FIM_QUADROS_PILHAS) continue;
        if(LIMITE_QUADROS_USUARIO > 0 && capacidade_quadros_usuario == LIMITE_QUADROS_USUARIO) break;
        estado_quadros[i] = QUADRO_LIVRE;
        capacidade_quadros_usuario++;
    }

    return 0;
}

// informa ao resumo a capacidade real, inclusive quando o limite 0 usa todos os quadros disponíveis.
int quadros_capacidade_usuario() {
    return capacidade_quadros_usuario;
}

char *quadros_nome_substituicao() {
    if(POLITICA_SUBSTITUICAO == SUBSTITUICAO_LRU) return "lru";
    return "fifo";
}

void quadros_protege_dados(int pid) {
    pid_dados_protegidos = pid;
}

void quadros_envelhece() {
    if(POLITICA_SUBSTITUICAO != SUBSTITUICAO_LRU) return;

    // a fila contém os quadros em uso, atualizamos também os dados do processo em execução
    for(int i = 0; i < quantidade_quadros_fila; i++) {
        struct DonoQuadro *dono = &donos_quadros[fila_quadros[i]];
        int entrada = *dono->entrada;
        if((entrada & MASCARA_TIPO_PAGINA) == 0) continue;

        // os acessos antigos perdem peso, o bit mais significativo registra o acesso mais recente
        int idade = dono->idade >> 1;
        if((entrada & BIT_ACESSO_PAGINA) != 0) {
            idade = idade | 0x80;
            *dono->entrada = entrada & ~BIT_ACESSO_PAGINA; // limpa só o bit de acesso para o próximo tique
        }
        dono->idade = idade;
    }
}

// escolhe a vítima conforme a política, ou -1 se ninguém pode sair da RAM.
int quadros_escolhe_vitima(int *preservada) {
    int escolhido = -1;
    int menor_idade = 256; // maior que qualquer valor do contador de 8 bits

    for(int i = 0; i < quantidade_quadros_fila; i++) {
        int quadro = fila_quadros[i];
        struct DonoQuadro *dono = &donos_quadros[quadro];

        // em uma instrução que cruza a borda, a página do opcode deve sobreviver à leitura da outra
        if(dono->entrada == preservada) continue;
        int tipo = *dono->entrada & MASCARA_TIPO_PAGINA;
        if(tipo != PAGINA_SO_LEITURA) {
            // dados e pilha só podem sair enquanto seu dono está fora da CPU
            if(tipo != PAGINA_LIMPA && tipo != PAGINA_MODIFICAVEL) continue;
            if(dono->setor_troca == SEM_SETOR_TROCA || dono->pid == pid_dados_protegidos) continue;
        }

        // no FIFO, o primeiro elegível é o mais antigo, no LRU, procuramos a menor idade
        if(POLITICA_SUBSTITUICAO == SUBSTITUICAO_FIFO) return quadro;
        if(dono->idade < menor_idade) {
            menor_idade = dono->idade;
            escolhido = quadro;
        }
    }

    return escolhido;
}

int quadros_reserva(int pid, int *entrada, int setor_troca, int *preservada) {
    if(pid <= 0 || entrada == 0) return -1;

    // usa um quadro livre, se tiver, assim a substituição só acontece quando está cheio
    int quadro;
    for(quadro = 0; quadro < LIMITE_QUADROS_DISCO; quadro++) {
        if(estado_quadros[quadro] == QUADRO_LIVRE) break;
    }

    if(quadro == LIMITE_QUADROS_DISCO) {
        quadro = quadros_escolhe_vitima(preservada);
        if(quadro == -1) return -1;

        struct DonoQuadro *vitima = &donos_quadros[quadro];
        int tipo = *vitima->entrada & MASCARA_TIPO_PAGINA;
        // se a gravação falhar, conserva o quadro, a entrada e a posição na fila do dono antigo
        if(tipo == PAGINA_MODIFICAVEL && disco_escreve_troca(vitima->setor_troca, quadro) != 0) return -1;

        // código e dados limpos já têm cópia no disco. em todos os casos, invalida a entrada antiga
        *vitima->entrada = 0;
        quadros_libera(quadro);
    }

    // o novo dono já fica registrado na reserva, sua página só fica presente depois de preenchida
    donos_quadros[quadro].pid = pid;
    donos_quadros[quadro].entrada = entrada;
    donos_quadros[quadro].setor_troca = setor_troca;
    donos_quadros[quadro].idade = 0; // o histórico pertence à página que acabou de entrar
    estado_quadros[quadro] = QUADRO_EM_USO;
    fila_quadros[quantidade_quadros_fila] = quadro;
    quantidade_quadros_fila++;
    return quadro;
}

int quadros_em_uso(int quadro) {
    // valida o índice antes de acessar a tabela
    if(quadro < 0 || quadro >= LIMITE_QUADROS_DISCO) return 0;

    return estado_quadros[quadro] == QUADRO_EM_USO;
}

// quando um processo morre ou um quadro é reutilizado, remove sua ocupação da fila.
void quadros_remove_fifo(int quadro) {
    for(int i = 0; i < quantidade_quadros_fila; i++) {
        if(fila_quadros[i] != quadro) continue;

        // desloca quem estava depois, preservando a ordem dos outros quadros
        for(int j = i; j < quantidade_quadros_fila - 1; j++) {
            fila_quadros[j] = fila_quadros[j + 1];
        }
        quantidade_quadros_fila--;
        return;
    }
}

int quadros_libera(int quadro) {
    // só libera um quadro entregue pelo gerenciador, isso protege o SO e evita devolver duas vezes
    if(!quadros_em_uso(quadro)) return -1;

    quadros_remove_fifo(quadro);
    donos_quadros[quadro].pid = 0;
    donos_quadros[quadro].entrada = 0;
    donos_quadros[quadro].setor_troca = SEM_SETOR_TROCA;
    donos_quadros[quadro].idade = 0;
    estado_quadros[quadro] = QUADRO_LIVRE;
    return 0;
}
