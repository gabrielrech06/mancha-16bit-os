# Teste de exceção de memória

Ordem observada no console.

- T3: excecao 5 (pagina ausente) pid=2 ip salvo=0x0004
- OK
- T3: excecao 5 (pagina ausente) pid=1 ip salvo=0x0044

| Processos terminados | Vetor 1 | Vetor 5 | Faltas atendidas | Faltas fatais | Tempo total (instruções) | Encerramento |
|---:|---:|---:|---:|---:|---:|---|
| 2 | 0 | 4 | 2 | 2 | 55927 | HALT |
