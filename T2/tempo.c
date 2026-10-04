#include "tempo.h"

// inicializa um tempo com zero instruções.
void tempo_zera(struct Tempo *tempo) {
    tempo->alto = 0;
    tempo->baixo = 0;
}

// copia as duas partes de um tempo.
void tempo_copia(struct Tempo *src, struct Tempo *dest) {
    dest->alto = src->alto;
    dest->baixo = src->baixo;
}

// soma dois tempos, levando um bloco para alto quando baixo chega à BASE_TEMPO.
// usa variáveis locais para permitir que resultado também seja a ou b.
void tempo_soma(struct Tempo *a, struct Tempo *b, struct Tempo *resultado) {
    int alto = a->alto + b->alto;
    int baixo = a->baixo + b->baixo;

    if(baixo >= BASE_TEMPO) {
        baixo = baixo - BASE_TEMPO;
        alto++;
    }

    resultado->alto = alto;
    resultado->baixo = baixo;
}

// calcula fim - inicio. se faltar na parte baixa, empresta um bloco da parte alta.
// já pressupõe fim >= inicio.
void tempo_subtrai(struct Tempo *fim, struct Tempo *inicio, struct Tempo *resultado) {
    int alto = fim->alto - inicio->alto;
    int baixo = fim->baixo - inicio->baixo;

    if(baixo < 0) {
        baixo = baixo + BASE_TEMPO;
        alto--;
    }

    resultado->alto = alto;
    resultado->baixo = baixo;
}

// acrescenta um dígito decimal à direita de um Tempo: valor * 10 + digito.
// separa a multiplicação para que a parte baixa não ultrapasse um int.
void tempo_anexa_digito(struct Tempo *valor, int digito) {
    valor->alto = valor->alto * 10 + valor->baixo / 1000;
    valor->baixo = (valor->baixo % 1000) * 10 + digito;
}

// divide um Tempo por um inteiro positivo, descartando a parte fracionária.
// o divisor deve ser maior que zero. resultado pode ser o próprio total.
void tempo_divide(struct Tempo *total, int divisor, struct Tempo *resultado) {
    struct Tempo origem;
    struct Tempo resto;
    struct Tempo denominador;
    tempo_copia(total, &origem);
    tempo_zera(&resto);
    tempo_zera(resultado);

    denominador.alto = divisor / BASE_TEMPO;
    denominador.baixo = divisor % BASE_TEMPO;

    // alto tem até cinco dígitos, seguido pelos quatro dígitos de baixo
    int fator = 10000;
    for(int posicao = 0; posicao < 9; posicao++) {
        if(posicao == 5) fator = 1000;

        int parte = origem.alto;
        if(posicao >= 5) parte = origem.baixo;
        int digito = (parte / fator) % 10;
        tempo_anexa_digito(&resto, digito);

        // encontra o próximo dígito do quociente. são no máximo nove subtrações.
        int quociente = 0;
        while(resto.alto > denominador.alto || (resto.alto == denominador.alto && resto.baixo >= denominador.baixo)) {
            tempo_subtrai(&resto, &denominador, &resto);
            quociente++;
        }

        tempo_anexa_digito(resultado, quociente);
        fator = fator / 10;
    }
}
