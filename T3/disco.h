#ifndef DISCO_H
#define DISCO_H

// carrega um setor do disco 0 diretamente em um quadro já reservado.
// retorna 0 se a leitura terminou com sucesso, ou -1 se não conseguiu carregar.
int disco_le_quadro(int face, int trilha, int setor, int quadro);

#endif
