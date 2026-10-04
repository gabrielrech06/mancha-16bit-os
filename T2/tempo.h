#ifndef TEMPO_H
#define TEMPO_H

#define BASE_TEMPO 10000

// tempo em instruções, dividido em blocos de BASE_TEMPO.
// baixo fica entre 0 e 9999. alto guarda a quantidade de blocos completos.
// com `alto` não negativo, essa representação comporta até 327.679.999 instruções.
struct Tempo {
    int alto;
    int baixo;
};

void tempo_zera(struct Tempo *tempo);
void tempo_copia(struct Tempo *origem, struct Tempo *destino);
void tempo_soma(struct Tempo *a, struct Tempo *b, struct Tempo *resultado);
void tempo_subtrai(struct Tempo *fim, struct Tempo *inicio, struct Tempo *resultado);
void tempo_divide(struct Tempo *total, int divisor, struct Tempo *resultado);   // divide um tempo por um inteiro positivo, descartando a parte fracionária.

#endif
