# Comparação FIFO vs LRU no T3

Mesma carga em todas as rodadas, com a sequência `A, B, A, C, A, D` repetida em [carga.c](../testes/carga.c).
O limite `0` usa todos os quadros disponíveis. O tempo está em instruções.

| Política | Limite | Quadros disponíveis | Faltas atendidas | Tempo total | Resultado |
|---|---:|---:|---:|---:|---|
| fifo | 0 | 33 | 5 | 1897794 | concluiu |
| fifo | 8 | 8 | 5 | 1897794 | concluiu |
| fifo | 6 | 6 | 5 | 1897794 | concluiu |
| fifo | 5 | 5 | 61 | 2286650 | concluiu |
| fifo | 4 | 4 | 73 | 2367862 | concluiu |
| fifo | 3 | 3 | 109 | 2610138 | concluiu |
| fifo | 2 | 2 | 145 | 2849467 | concluiu |
| fifo | 1 | 1 | 0 | 20749 | sem_conclusao |
| lru | 0 | 33 | 5 | 1965301 | concluiu |
| lru | 8 | 8 | 5 | 1965301 | concluiu |
| lru | 6 | 6 | 5 | 1965301 | concluiu |
| lru | 5 | 5 | 38 | 2200762 | concluiu |
| lru | 4 | 4 | 52 | 2290430 | concluiu |
| lru | 3 | 3 | 144 | 2919123 | concluiu |
| lru | 2 | 2 | 145 | 2891712 | concluiu |
| lru | 1 | 1 | 0 | 20749 | sem_conclusao |

Menor limite que concluiu entre os testados.

- fifo com 2 quadros.
- lru com 2 quadros.
