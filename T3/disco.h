#ifndef DISCO_H
#define DISCO_H

// carrega um setor do disco 0 diretamente em um quadro já reservado.
// retorna 0 se a leitura terminou com sucesso, ou -1 se não conseguiu carregar.
int disco_le_quadro(int face, int trilha, int setor, int quadro);

// leem ou gravam a página de dados no setor de troca da sua posição na tabela de processos.
// retornam 0 em caso de sucesso ou -1 em caso de erro.
int disco_le_troca(int setor, int quadro);
int disco_escreve_troca(int setor, int quadro);

#endif
