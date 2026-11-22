// executor de uma única execução do Mancha, sem a interface em curses.
// compilado pelo GCC. o kernel do .mob continua executando na CPU simulada.
// reutiliza a CPU e os dispositivos, incluindo o caminho normal das interrupções de console.

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "cpu.h"
#include "objeto.h"

#define LIMITE_PADRAO 5000000L
#define TAM_LINHA 256

struct Entrada {
    long instrucao;           // valor de cpu_num_instrucoes(), contado desde o boot
    unsigned char caractere;  // byte que será entregue ao console nesse instante
};

static void uso(FILE *destino, const char *executavel) {
    fprintf(destino,
        "uso: %s programa.mob [--disco imagem.img] [--entrada arquivo.txt] [--saida arquivo.txt] [--limite N]\n"
        "  --disco: monta a imagem na unidade 0 e grava de volta ao sair\n"
        "  sem --entrada: executa sem inserir caracteres\n"
        "  sem --saida: escreve a saida do console em stdout\n"
        "  --limite: maximo de instrucoes/passos; padrao %ld\n"
        "  log de entradas e encerramento: stderr\n", executavel, LIMITE_PADRAO);
}

// lê um número decimal sem sinal e verifica se ele cabe no long do computador.
static bool le_numero(const char *texto, long *valor, char **fim) {
    if(!isdigit((unsigned char)*texto)) return false;
    errno = 0;
    *valor = strtol(texto, fim, 10);
    return errno != ERANGE;
}

// espaços separam as duas colunas. linhas em branco e comentários são permitidos.
static char *pula_espacos(char *texto) {
    while(isspace((unsigned char)*texto)) texto++;
    return texto;
}

// aceita um caractere ASCII visível ou um escape para newline, tab, CR, espaço e barra.
static bool le_caractere(const char *texto, size_t tamanho, unsigned char *caractere) {
    if(tamanho == 1 && (unsigned char)texto[0] >= 33 && (unsigned char)texto[0] <= 126) {
        *caractere = (unsigned char)texto[0];
        return true;
    }
    if(tamanho != 2 || texto[0] != '\\') return false;

    switch(texto[1]) {
        case 'n': *caractere = '\n'; return true;
        case 't': *caractere = '\t'; return true;
        case 'r': *caractere = '\r'; return true;
        case 's': *caractere = ' '; return true;
        case '\\': *caractere = '\\'; return true;
        default: return false;
    }
}

// lê o roteiro antes de executar. até 256 bytes no total cabem no buffer de entrada, mesmo que o programa ainda não tenha consumido nenhum deles.
static bool le_entradas(const char *arquivo, long limite, struct Entrada *entradas, size_t *quantidade) {
    *quantidade = 0;
    if(arquivo == NULL) return true;

    FILE *f = fopen(arquivo, "r");
    if(f == NULL) {
        fprintf(stderr, "erro ao abrir entradas '%s': %s\n", arquivo, strerror(errno));
        return false;
    }

    char linha[TAM_LINHA];
    size_t numero_linha = 0;
    bool sucesso = true;
    while(fgets(linha, sizeof(linha), f) != NULL) {
        numero_linha++;
        const char *erro = NULL;
        char *inicio = pula_espacos(linha);
        char *fim;
        long instrucao;
        unsigned char caractere;

        if(strchr(linha, '\n') == NULL && !feof(f)) {
            erro = "linha muito longa";
        }
        else if(*inicio == '\0' || *inicio == '#') {
            continue;
        }
        else if(!le_numero(inicio, &instrucao, &fim) || !isspace((unsigned char)*fim)) {
            erro = "esperado: numero de instrucoes e caractere";
        }
        else {
            inicio = pula_espacos(fim);
            fim = inicio;
            while(*fim != '\0' && !isspace((unsigned char)*fim)) fim++;
            char *resto = pula_espacos(fim);

            if(!le_caractere(inicio, (size_t)(fim - inicio), &caractere))
                erro = "caractere invalido: use um byte ASCII ou um escape documentado";
            else if(*resto != '\0' && *resto != '#')
                erro = "conteudo extra depois do caractere";
            else if(instrucao >= limite)
                erro = "instante deve ser menor que o limite de execucao";
            else if(*quantidade > 0 && instrucao < entradas[*quantidade - 1].instrucao)
                erro = "instantes devem estar em ordem crescente, permitindo empates";
            else if(*quantidade == CONSOLE_ENTRADA_MAX)
                erro = "roteiro excede a capacidade de 256 caracteres";
            else {
                entradas[*quantidade].instrucao = instrucao;
                entradas[*quantidade].caractere = caractere;
                (*quantidade)++;
            }
        }

        if(erro != NULL) {
            fprintf(stderr, "%s:%zu: %s\n", arquivo, numero_linha, erro);
            sucesso = false;
            break;
        }
    }
    if(ferror(f)) {
        fprintf(stderr, "erro durante a leitura de '%s'\n", arquivo);
        sucesso = false;
    }
    fclose(f);
    return sucesso;
}

// impede que --saida apague o próprio .mob ou o roteiro, inclusive por outro nome/link.
static bool mesmo_arquivo(const char *a, const char *b) {
    if(a == NULL || b == NULL) return false;
    struct stat sa, sb;
    return stat(a, &sa) == 0 && stat(b, &sb) == 0 && sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

// copia cada trecho produzido e libera somente o buffer de saída do operador. isso evita perder o começo de saídas maiores que o buffer da interface.
// não altera entrada, portas, prontidão de E/S nem o estado dos processos do SO.
static bool grava_console(disp_t *disp, FILE *saida) {
    int quantidade;
    const char *texto = console_saida(disp, &quantidade);
    if(quantidade == 0) return true;
    if(fwrite(texto, 1, (size_t)quantidade, saida) != (size_t)quantidade) return false;
    console_limpa_saida(disp);
    return true;
}

int main(int argc, char **argv) {
    if(argc == 2 && strcmp(argv[1], "--help") == 0) {
        uso(stdout, argv[0]);
        return 0;
    }
    if(argc < 2 || argv[1][0] == '-') {
        uso(stderr, argv[0]);
        return 1;
    }

    const char *programa = argv[1];
    const char *arquivo_disco = NULL;
    const char *arquivo_entrada = NULL;
    const char *arquivo_saida = NULL;
    long limite = LIMITE_PADRAO;
    bool limite_informado = false;

    for(int i = 2; i < argc; i++) {
        const char *opcao = argv[i];
        if(i + 1 >= argc) {
            fprintf(stderr, "opcao sem valor: %s\n", opcao);
            return 1;
        }
        const char *valor = argv[++i];
        if(strcmp(opcao, "--disco") == 0 && arquivo_disco == NULL) {
            arquivo_disco = valor;
        }
        else if(strcmp(opcao, "--entrada") == 0 && arquivo_entrada == NULL) {
            arquivo_entrada = valor;
        }
        else if(strcmp(opcao, "--saida") == 0 && arquivo_saida == NULL) {
            arquivo_saida = valor;
        }
        else if(strcmp(opcao, "--limite") == 0 && !limite_informado) {
            char *fim;
            if(!le_numero(valor, &limite, &fim) || *fim != '\0' || limite <= 0) {
                fprintf(stderr, "limite invalido: %s\n", valor);
                return 1;
            }
            limite_informado = true;
        }
        else {
            fprintf(stderr, "opcao desconhecida ou repetida: %s\n", opcao);
            return 1;
        }
    }

    struct Entrada entradas[CONSOLE_ENTRADA_MAX];
    size_t quantidade_entradas;
    if(!le_entradas(arquivo_entrada, limite, entradas, &quantidade_entradas)) return 1;
    if(mesmo_arquivo(arquivo_saida, programa) || mesmo_arquivo(arquivo_saida, arquivo_entrada) ||
       mesmo_arquivo(arquivo_saida, arquivo_disco)) {
        fprintf(stderr, "saida deve ser um arquivo diferente do programa, do roteiro e do disco\n");
        return 1;
    }
    if(mesmo_arquivo(arquivo_disco, programa) || mesmo_arquivo(arquivo_disco, arquivo_entrada)) {
        fprintf(stderr, "imagem de disco deve ser diferente do programa e do roteiro\n");
        return 1;
    }

    mem_t *mem = mem_cria();
    if(mem == NULL) {
        fprintf(stderr, "sem memoria para criar o simulador\n");
        return 1;
    }
    disp_t *disp = disp_cria(mem);
    cpu_t *cpu = cpu_cria(mem, disp);
    simbolo_t *simbolos = NULL;
    char erro[256];
    int resultado = 1;
    FILE *saida = NULL;

    if(!obj_carrega(programa, mem, &simbolos, erro, sizeof(erro))) {
        fprintf(stderr, "erro ao carregar '%s': %s\n", programa, erro);
        goto fim;
    }

    if(arquivo_disco != NULL) {
        // o simulador também aceita discos vazios. aqui exigimos uma imagem existente para o teste.
        FILE *imagem = fopen(arquivo_disco, "rb");
        if(imagem == NULL) {
            fprintf(stderr, "erro ao abrir disco '%s': %s\n", arquivo_disco, strerror(errno));
            goto fim;
        }
        fclose(imagem);
        if(!disp_monta_disco(disp, 0, arquivo_disco, erro, sizeof(erro))) {
            fprintf(stderr, "erro ao montar disco '%s': %s\n", arquivo_disco, erro);
            goto fim;
        }
        fprintf(stderr, "disco=%s\n", arquivo_disco);
    }

    saida = arquivo_saida == NULL ? stdout : fopen(arquivo_saida, "wb");
    if(saida == NULL) {
        fprintf(stderr, "erro ao abrir saida '%s': %s\n", arquivo_saida, strerror(errno));
        goto fim;
    }
    fprintf(stderr, "programa=%s\nroteiro=%s\nlimite=%ld\n", programa, arquivo_entrada == NULL ? "nenhum" : arquivo_entrada, limite);

    cpu_liga(cpu);
    size_t proxima_entrada = 0;

    while(!cpu_parada(cpu) && cpu_num_instrucoes(cpu) < limite) {
        long instrucao = cpu_num_instrucoes(cpu);

        // insere todos os caracteres desse instante, na ordem das linhas do roteiro.
        // o próximo passo da CPU já pode reconhecer a interrupção de console pendente.
        while(proxima_entrada < quantidade_entradas && entradas[proxima_entrada].instrucao == instrucao) {
            unsigned char c = entradas[proxima_entrada].caractere;
            console_poe_entrada(disp, (char)c);
            fprintf(stderr, "entrada instrucao=%ld byte=0x%02X\n", instrucao, c);
            proxima_entrada++;
        }

        cpu_executa_1(cpu);
        if(!grava_console(disp, saida)) {
            fprintf(stderr, "erro ao gravar a saida do console\n");
            goto fim;
        }
    }

    // HALT encerra a execução completa, inclusive a impressão feita pelo kernel.
    // atingir o limite ou parar antes de enviar todo o roteiro são execuções incompletas.
    resultado = cpu_parada(cpu) ? 0 : 2;
    if(resultado == 0 && proxima_entrada != quantidade_entradas) resultado = 3;
    fprintf(stderr, "resultado=%s instrucoes=%ld entradas_enviadas=%zu entradas_previstas=%zu\n",
        resultado == 0 ? "halt" : resultado == 2 ? "limite" : "halt_com_entradas_pendentes",
        cpu_num_instrucoes(cpu), proxima_entrada, quantidade_entradas);
    if(resultado == 2) fprintf(stderr, "execucao incompleta: limite atingido; ip=%04X\n", cpu_r(cpu, 7));
    if(resultado == 3) fprintf(stderr, "execucao incompleta: programa parou antes de enviar todo o roteiro\n");

fim:
    if(saida != NULL) {
        int fechamento = saida == stdout ? fflush(saida) : fclose(saida);
        if(fechamento != 0) {
            fprintf(stderr, "erro ao finalizar a escrita da saida\n");
            resultado = 1;
        }
    }
    obj_libera_simbolos(simbolos);
    cpu_destroi(cpu);
    disp_destroi(disp);
    mem_destroi(mem);
    return resultado;
}
