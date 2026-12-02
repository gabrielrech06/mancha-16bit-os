# Comparação FIFO vs LRU com 5 filhos

O limite `0` usa todos os quadros disponíveis. O tempo está em instruções.
Os valores por filho seguem a ordem de A a E (PIDs 2 a 6). O total de faltas inclui o init.

| Política | Limite | Quadros | Preempções A-E | Faltas A-E | Faltas totais | Tempo total | Resultado |
|---|---:|---:|---|---|---:|---:|---|
| fifo | 0 | 33 | 12 / 11 / 11 / 12 / 12 | 5 / 5 / 5 / 5 / 5 | 26 | 5324278 | concluiu |
| lru | 0 | 33 | 14 / 14 / 14 / 14 / 14 | 5 / 5 / 5 / 5 / 5 | 26 | 6212903 | concluiu |
| fifo | 16 | 16 | 18 / 17 / 17 / 19 / 18 | 54 / 53 / 53 / 58 / 53 | 273 | 7757764 | concluiu |
| lru | 16 | 16 | 26 / 25 / 26 / 26 / 26 | 83 / 82 / 82 / 85 / 82 | 416 | 10967068 | concluiu |
| fifo | 3 | 3 | 19 / 19 / 19 / 19 / 20 | 76 / 76 / 76 / 77 / 76 | 388 | 8406406 | concluiu |
| lru | 3 | 3 | 22 / 22 / 22 / 22 / 21 | 96 / 96 / 96 / 96 / 96 | 485 | 9466621 | concluiu |
