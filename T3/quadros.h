#ifndef QUADROS_H
#define QUADROS_H

#define TAM_QUADRO 512
#define TOTAL_QUADROS 2048 // tem 1 MiB de memória física no simulador

// recebe o número do primeiro quadro inteiro depois da imagem do SO.
// retorna 0 em caso de sucesso, ou -1 se o limite for incompatível com o mapa do SO.
int quadros_inicializa(int primeiro_livre);

// reserva um quadro físico e retorna seu número, ou -1 se não tiver quadro livre.
int quadros_reserva();

// retorna 1 se o gerenciador já entregou esse quadro e ele ainda tá em uso.
int quadros_em_uso(int quadro);

// devolve um quadro reservado. retorna 0 em caso de sucesso, ou -1 se não estava em uso.
int quadros_libera(int quadro);

#endif