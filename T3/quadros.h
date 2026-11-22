#ifndef QUADROS_H
#define QUADROS_H

#define TAM_QUADRO 512
#define TOTAL_QUADROS 2048  // tem 1 MiB de memória física no simulador
#define SEM_SETOR_TROCA -1  // código já tem uma cópia no binário e não precisa de setor de troca

// recebe o número do primeiro quadro inteiro depois da imagem do SO.
// retorna 0 em caso de sucesso, ou -1 se o limite for incompatível com o mapa do SO.
int quadros_inicializa(int primeiro_livre);

// configuração efetiva para a impressão das métricas.
int quadros_capacidade_usuario();
char *quadros_nome_substituicao();

// reserva um quadro para o PID e a entrada indicados, substituindo uma página se preciso.
// o setor de troca identifica onde salvar os dados. preservada é a entrada do código a manter, ou 0.
// retorna o número do quadro ou -1.
int quadros_reserva(int pid, int *entrada, int setor_troca, int *preservada);

// protege os dados e a pilha do processo em execução. recebe 0 quando nenhum processo executa.
void quadros_protege_dados(int pid);

// chamado pelo relógio. no LRU, atualiza as idades e limpa o bit de acesso das páginas presentes.
void quadros_envelhece();

// retorna 1 se o gerenciador já entregou esse quadro e ele ainda tá em uso.
int quadros_em_uso(int quadro);

// devolve um quadro reservado. retorna 0 em caso de sucesso, ou -1 se não estava em uso.
int quadros_libera(int quadro);

#endif
