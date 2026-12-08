# Relatório do T2: Escalonamento Preemptivo e Métricas

## 1. Introdução

Esse relatório documenta a implementação dos escalonadores preemptivos *round-robin* (RR) e por prioridade dinâmica no sistema operacional do Mancha, além da infraestrutura de coleta de métricas globais e por processo exibida no encerramento do `init`. Também apresenta a avaliação experimental comparando as duas políticas com *quantums* de 2, 4 e 8 interrupções do relógio sob dois cenários, carga intensiva de CPU e carga com bloqueio em leitura, totalizando 12 execuções.

Todos os tempos apresentados são medidos em **instruções do simulador**. Os registros completos e logs de cada execução estão em [metricas/](../metricas/).

## 2. Implementação

### 2.1. Políticas de escalonamento

As duas políticas compartilham a fila de prontos (`fila_prontos`), o controle de `quantum_restante` e as transições de estado em [kernel.c](../kernel.c). Quando um processo é criado ou desbloqueado, entra no final da fila. A cada interrupção do relógio, `quantum_restante` é decrementado se houver processo em `EXECUTANDO`; ao atingir zero, o processo sofre preempção e retorna ao fim da fila. Chamadas de sistema que não bloqueiam preservam o processo corrente e seu *quantum* restante; da mesma forma, o desbloqueio de outro processo não provoca preempção imediata.

- **Round-robin:** seleciona sempre o primeiro índice de `fila_prontos`.
- **Prioridade dinâmica:** percorre `fila_prontos` e seleciona o processo com menor valor numérico de prioridade, desempatando pela ordem da fila. Como o compilador `mcc` não possui ponto flutuante, a prioridade usa escala inteira de 1.000 (valor inicial `0,5` armazenado como `500`). Sempre que o processo perde a CPU por bloqueio ou esgotamento da fatia, sua prioridade é atualizada em aritmética inteira com base nas interrupções consumidas:

```text
usado = QUANTUM - quantum_restante
fracao_usada = usado * 1000 / QUANTUM
prioridade = (prioridade + fracao_usada) / 2
```

Processos que consomem fatias completas tendem a elevar seu valor numérico, enquanto processos que bloqueiam cedo mantêm valores menores e ganham preferência nas seleções seguintes.

### 2.2. Coleta de métricas e medição de tempo

Para preservar o histórico mesmo após a morte de um processo e a reutilização de sua entrada na tabela (capacidade de 16 processos simultâneos), as métricas são armazenadas em um vetor separado de até 64 registros (`metricas_processos`). A contabilização é centralizada em `so_muda_estado()`: antes de cada transição real, calcula-se a permanência no estado anterior e atualizam-se os contadores globais e individuais.

Foram coletadas as métricas exigidas: processos criados (incluindo o `init`), tempo total (do início do relógio à morte do `init`), tempo ocioso (todos os processos vivos bloqueados), contagem de interrupções por vetor (syscalls no vetor 7), preempções globais e por processo, tempo de retorno (`termino - criacao`), entradas e tempos em `PRONTO`, `BLOQUEADO` e `EXECUTANDO`, e tempo médio de resposta.

O tempo de resposta mede exclusivamente o intervalo entre o desbloqueio (`BLOQUEADO` → `PRONTO`) e a seleção seguinte para `EXECUTANDO`, desconsiderando a primeira seleção após a criação, retomadas por preempção e a espera pelo evento de E/S durante o bloqueio. A média é truncada para instruções inteiras (ou marcada como `sem amostras` quando não há amostras concluídas).

Para representar durações acima do limite de 16 bits, utilizou-se `struct Tempo` com partes `alto` e `baixo` na base 10.000 ([tempo.c](../tempo.c) e [tempo.h](../tempo.h)). Como o relógio contabiliza também instruções executadas pelo kernel, os tempos nos estados refletem o tempo total de permanência. Na morte do `init`, `so_metricas_finaliza()` congela `tempo_total`, fecha os períodos ainda abertos (sinalizando eventuais processos restantes como ativos ao encerrar) e a [ponte.asm](../ponte.asm) desliga o relógio antes da impressão do resumo para que a saída não altere as medições.

## 3. Metodologia e resultados experimentais

Todas as 12 execuções mantiveram intervalo do relógio de 20.000 instruções, pilha de 256 palavras por processo e laços de 600 iterações em `trabalho_cpu()` ([programas.c](../programas.c)). Os *quantums* de 2, 4 e 8 interrupções correspondem a fatias nominais de 40.000, 80.000 e 160.000 instruções, sujeitas à fase do relógio na seleção e ao custo de atendimento do SO.

Para eliminar variações de digitação manual, as rodadas foram executadas pelo executor sem interface ([executa.c](../testes/executa.c)) por meio de [rodar_todos.sh](../testes/rodar_todos.sh), que ajusta as constantes em cópias temporárias sem alterar os arquivos originais. Todas as 12 configurações atingiram `halt` dentro do limite de 5.000.000 de passos. Para reproduzir a partir da raiz do repositório (mais detalhes em [README.md](../testes/README.md)):

```bash
make -C T2/testes rodar-todos
```

### 3.1. Carga intensiva de CPU (`DEMO_CPU`)

**Objetivo e metodologia.** Avaliar o efeito da variação do *quantum* e comparar RR e prioridade dinâmica quando todos os processos são limitados por CPU. Na `DEMO_CPU` ([programas.c](../programas.c)), o `init` (PID 1) cria um filho (PID 2), imprime `O` 20 vezes intercalando chamadas a `trabalho_cpu()`, mata o filho (que imprime `I` continuamente com o mesmo cálculo) e se encerra. Como a escrita no console do simulador nunca bloqueia, a alternância ocorre apenas por preempção.

**Resultados e análise.** Todas as rodadas criaram 2 processos, com tempo ocioso zero e nenhuma interrupção de console. Cada política na tabela vincula ao registro completo da execução:

| Política | Quantum | Tempo total | Preempções | Letras `I` | Syscall (7) | Relógio (10) |
|---|---:|---:|---:|---:|---:|---:|
| [RR](../metricas/cpu_rr_q2.txt) | 2 | 516.700 | 12 | 18 | 42 | 25 |
| [RR](../metricas/cpu_rr_q4.txt) | 4 | 512.186 | 6 | 19 | 43 | 25 |
| [RR](../metricas/cpu_rr_q8.txt) | 8 | 429.523 | 2 | 13 | 37 | 21 |
| [Prioridade](../metricas/cpu_prioridade_q2.txt) | 2 | 517.066 | 12 | 18 | 42 | 25 |
| [Prioridade](../metricas/cpu_prioridade_q4.txt) | 4 | 512.245 | 6 | 19 | 43 | 25 |
| [Prioridade](../metricas/cpu_prioridade_q8.txt) | 8 | 429.576 | 2 | 13 | 37 | 21 |

- **Efeito do *quantum* e equivalência entre políticas:** aumentar o *quantum* reduziu as preempções de 12 para 6 e 2 em ambos os escalonadores. RR e prioridade produziram exatamente as mesmas preempções e impressões, com tempos totais muito próximos, resultado compatível com o comportamento de processos limitados por CPU, sem bloqueios que favoreçam um deles pela prioridade dinâmica.
- **Interpretação do tempo total:** a queda de tempo no *quantum* 8 não decorre apenas de menos preempções, mas também do menor volume de trabalho realizado pelo filho antes de o `init` completar suas 20 iterações e encerrá-lo (13 letras `I` contra 18 e 19 nos *quantums* menores; no RR, o tempo do filho em `EXECUTANDO` caiu de 235.457 para 159.077 instruções).
- **Respostas:** sem bloqueios, todos os processos registraram `sem amostras` para resposta média.

### 3.2. Carga com bloqueio por entrada (`DEMO_BLOQUEIO`)

**Objetivo e metodologia.** Comparar o tempo de resposta de um processo interativo disputando CPU com dois processos limitados por CPU. Na `DEMO_BLOQUEIO` ([programas.c](../programas.c)), o `init` (PID 1, leitor) cria dois filhos de cálculo (PID 2 imprimindo `O` e PID 3 imprimindo `I`) e entra em laço de leitura de console, bloqueando quando não há entrada, imprimindo `[c]` ao retomar e encerrando os filhos e a si próprio ao receber `q`.

Nas seis execuções, o roteiro determinístico [entrada.txt](../testes/entrada.txt) injetou exatamente três caracteres (sem quebra de linha) nos passos globais do simulador `250.000` (`x`), `750.000` (`y`) e `1.250.000` (`q`), gerando 3 amostras de resposta concluídas por execução. O contador do executor difere do `tempo_total` do kernel porque inclui o boot anterior à ativação do relógio e a impressão final até o `halt`.

**Resultados e análise.** Todas as rodadas criaram 3 processos, registraram 3 interrupções de console e mantiveram tempo ocioso zero (os filhos executavam enquanto o leitor aguardava entrada):

| Política | Quantum | Tempo total | Preempções | Syscall (7) | Relógio (10) | Resposta média do leitor |
|---|---:|---:|---:|---:|---:|---:|
| [RR](../metricas/bloqueio_rr_q2.txt) | 2 | 1.331.462 | 33 | 112 | 66 | 65.256 |
| [RR](../metricas/bloqueio_rr_q4.txt) | 4 | 1.371.462 | 17 | 117 | 68 | 131.923 |
| [RR](../metricas/bloqueio_rr_q8.txt) | 8 | 1.452.563 | 9 | 125 | 72 | 212.183 |
| [Prioridade](../metricas/bloqueio_prioridade_q2.txt) | 2 | 1.292.320 | 32 | 109 | 64 | 25.610 |
| [Prioridade](../metricas/bloqueio_prioridade_q4.txt) | 4 | 1.292.466 | 16 | 111 | 64 | 52.325 |
| [Prioridade](../metricas/bloqueio_prioridade_q8.txt) | 8 | 1.291.558 | 8 | 112 | 64 | 51.811 |

- **Ganho de responsividade na prioridade dinâmica:** no RR, a resposta média do leitor cresceu com o *quantum* (65.256 → 131.923 → 212.183 instruções), já que ao desbloquear ele vai para o fim da fila e pode aguardar a vez dos dois filhos. Na prioridade dinâmica, como o leitor bloqueia rapidamente, mantém valor numérico menor que o dos filhos e é selecionado antes deles na próxima troca de contexto (sem interromper a fatia corrente). Isso reduziu a resposta média em **60,75%** no *quantum* 2, **60,34%** no *quantum* 4 e **75,58%** no *quantum* 8.
- **Variação entre *quantums* 4 e 8 na prioridade:** a resposta média com *quantum* 8 (51.811) ficou ligeiramente abaixo da obtida com *quantum* 4 (52.325). Como há apenas três eventos de entrada, a espera depende da fração restante da fatia em andamento no instante de cada chegada, não permitindo generalizar que o *quantum* 8 seja sempre mais responsivo em outros roteiros.
- **Tempo total e comportamento dos estados:** o tempo total ficou em torno de 1,29 milhão de instruções na prioridade dinâmica, enquanto no RR subiu de 1.331.462 para 1.452.563 por refletir a maior demora do leitor para consumir `q` e encerrar a demonstração. O leitor não sofreu preempção em nenhuma rodada (4 entradas em `PRONTO`, 3 em `BLOQUEADO` e 4 em `EXECUTANDO`), e seu tempo total em `PRONTO` (ex.: 396.570 no RR contra 157.789 na prioridade, no *quantum* 4) supera `3 × resposta_media` por incluir a espera inicial após a criação. Os filhos não bloquearam e podem exibir uma entrada a mais em `PRONTO` do que em `EXECUTANDO` quando são mortos enquanto aguardam na fila (ex.: PID 2 no RR com *quantum* 2: 18 contra 17).

### 3.3. Verificação de consistência das métricas

Nos registros completos das 12 execuções ([metricas/](../metricas/)), foram confirmadas as invariantes: o total de registros coincide com os processos criados; a soma das preempções por processo iguala o total global; o término do PID 1 coincide com `tempo_total`; apenas os vetores 7, 8 (em `DEMO_BLOQUEIO`) e 10 tiveram contagem não nula; e, para cada processo terminado, a soma dos tempos nos três estados iguala o tempo de retorno (`termino - criacao`). Por exemplo, no leitor em [bloqueio_rr_q4.txt](../metricas/bloqueio_rr_q4.txt): `396.570 + 943.400 + 29.044 = 1.369.014 = 1.371.462 - 2.448`.

## 4. Limitações e conclusão

As observações estão restritas às duas demonstrações e ao roteiro fixo de três entradas. Como os filhos executam indefinidamente até serem mortos pelo `init`, o volume total de trabalho realizado por eles varia conforme o escalonamento. A discretização do *quantum* em interrupções e da prioridade em aritmética inteira também limita a granularidade dos valores. Além disso, o acompanhamento de tempo pressupõe que interrupções não permaneçam desabilitadas por múltiplos intervalos de 20.000 instruções consecutivos (o hardware sinaliza apenas um estouro pendente). Por fim, o tempo ocioso foi zero em todas as rodadas e o console do simulador nunca bloqueia na escrita, deixando fora dos testes o estado de ociosidade total e o bloqueio de saída.

Nos experimentos realizados, o aumento do *quantum* reduziu consistentemente o número de preempções nas duas políticas. Na carga puramente de CPU, RR e prioridade dinâmica comportaram-se de forma equivalente; já na carga com bloqueio de entrada, a prioridade dinâmica reduziu o tempo médio de resposta do leitor entre 60,34% e 75,58% em relação ao RR, beneficiando o processo interativo sem impedir o progresso dos filhos entre as chegadas de entrada. A infraestrutura de coleta preservou o histórico após o encerramento dos processos e manteve consistência interna em todas as 12 execuções.
