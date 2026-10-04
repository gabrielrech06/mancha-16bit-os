# Relatório do T2: Parte III

## 1. Objetivo

Na Parte III, implementei dois escalonadores preemptivos no sistema operacional
do Mancha: round-robin e prioridade dinâmica. Também acrescentei a coleta de
métricas globais e por processo, apresentadas quando o `init` morre.

Nesse relatório, comparei as duas políticas de escalonamento usando quantums de 2, 4 e 8
interrupções do relógio. Usei uma demonstração com processos de cálculo e
outra com um leitor que bloqueia esperando entrada, totalizando 12 execuções.
Os resultados completos estão em [T2/metricas](../metricas/).

Todos os tempos apresentados são medidos em **instruções do simulador**.
O ponto separa milhares e a vírgula separa casas decimais.

## 2. Implementação

### 2.1. Round-robin

Usei uma fila de índices da tabela de processos. Quando um processo é criado
ou desbloqueado, ele entra no final da fila de prontos. O round-robin escolhe
sempre o primeiro dessa fila e o retira ao mudar seu estado para `EXECUTANDO`.

O SO mantém `quantum_restante`, inicializado com `QUANTUM` quando seleciona um
processo para executar. Cada interrupção do relógio desconta uma unidade,
desde que exista um processo executando. Quando a variável chega a zero, o
processo sofre preempção, muda para `PRONTO` e volta ao final da fila.

Uma chamada de sistema que não bloqueia mantém o processo atual e o quantum
restante. Se ele bloqueia ou morre, o escalonador seleciona outro processo.
O desbloqueio também não interrompe imediatamente o processo que está
executando, ele continua até bloquear, morrer ou esgotar sua fatia.

### 2.2. Prioridade dinâmica

A segunda política usa a mesma fila, o controle de quantum e a preempção.
A diferença está na seleção: percorre os processos prontos e escolhe aquele
com o menor valor numérico de prioridade. Em caso de empate, preserva a ordem
da fila.

Como o compilador do Mancha não tem ponto flutuante, representei a prioridade
na escala de 1000. A prioridade inicial de 0,5 é armazenada como 500.
Quando o processo bloqueia ou esgota o quantum, o SO calcula:

```text
usado = QUANTUM - quantum_restante
fracao_usada = usado * 1000 / QUANTUM
prioridade = (prioridade + fracao_usada) / 2
```

As divisões são inteiras. A fração utilizada é calculada pelo número de
interrupções consumidas, conforme a definição do quantum no enunciado.
Processos que usam fatias completas tendem a aumentar seu valor numérico;
processos que bloqueiam cedo tendem a receber valores menores e, assim,
maior preferência na próxima seleção.

As duas políticas e as mudanças de estado estão em [kernel.c](../kernel.c).

### 2.3. Coleta das métricas

Mantive um histórico separado da tabela de processos. Assim, liberar uma
entrada da tabela após a morte não apaga as métricas do processo anterior.
Cada registro guarda os instantes de criação e término, preempções,
entradas e tempos nos estados, além das amostras de resposta.

Centralizei a coleta nas mudanças de estado. Antes de alterar o estado, o
SO calcula quanto tempo o processo permaneceu no estado anterior e soma
essa duração ao registro. As entradas são contadas quando ocorre uma mudança
real para `PRONTO`, `BLOQUEADO` ou `EXECUTANDO`.

As métricas têm as seguintes definições:

| Métrica | O que foi contabilizado |
|---|---|
| Processos criados | Criações bem-sucedidas, incluindo o `init` |
| Tempo total | Do início da contagem do relógio até a morte do `init` |
| Tempo ocioso | Períodos sem processo pronto ou executando, com processos vivos bloqueados |
| Interrupções | Atendimentos de cada vetor; todas as syscalls usam o vetor 7 |
| Preempções | Esgotamentos de quantum, globalmente e por processo |
| Tempo de retorno | Instante do término menos instante da criação |
| Entradas e tempo nos estados | Contagem de entradas e permanência em cada estado |
| Resposta média | Média dos intervalos entre desbloquear e voltar a executar |

A resposta começa na mudança de `BLOQUEADO` para `PRONTO` e termina na seleção
seguinte para `EXECUTANDO`. A primeira seleção após a criação e as retomadas
após preempção não entram nessa média. Ela também não inclui a espera pela
chegada de um caractere enquanto o processo está bloqueado. Sem amostras
concluídas, a impressão informa `sem amostras`. A média existente é truncada
para instruções inteiras.

Para representar tempos maiores que um `int` do Mancha, usei `struct Tempo`,
com partes `alto` e `baixo` na base 10000. A soma, a subtração, a divisão e
a impressão trabalham com essa representação, sem juntar o tempo em um
inteiro de 16 bits. Essas operações estão em [tempo.c](../tempo.c) e
[tempo.h](../tempo.h).

O relógio conta também instruções executadas pelo SO. Portanto, os tempos nos
estados representam a permanência nesses estados, incluindo instruções do
SO durante esses períodos. Eles não medem somente o cálculo feito pelo
programa de usuário.

Quando o `init` morre, o SO fixa o instante final e fecha os períodos ainda
abertos. Se houver outros processos vivos, eles permanecem identificados
como ativos ao encerrar. A [ponte.asm](../ponte.asm) desliga o relógio antes
da impressão final, para que a escrita do relatório não aumente as métricas.

## 3. Configurações e metodologia

### 3.1. Parâmetros

Mantive os seguintes valores em todas as execuções:

| Parâmetro | Valor |
|---|---:|
| Intervalo do relógio | 20.000 instruções |
| Capacidade da tabela de processos | 16 processos simultâneos |
| Capacidade do histórico de métricas | 64 registros |
| Pilha de cada processo | 256 inteiros |
| Trabalho entre impressões | 600 iterações em `trabalho_cpu()` |
| Repetições do `init` na demo de CPU | 20 |

Variei a demonstração, o escalonador e o quantum:

| Demonstração | Escalonadores | Quantums |
|---|---|---|
| `DEMO_CPU` | Round-robin e prioridade | 2, 4 e 8 |
| `DEMO_BLOQUEIO` | Round-robin e prioridade | 2, 4 e 8 |

Com o intervalo escolhido, as fatias têm as seguintes durações nominais:

| Quantum em interrupções | Duração nominal em instruções |
|---:|---:|
| 2 | 40.000 |
| 4 | 80.000 |
| 8 | 160.000 |

O controle é feito por interrupções atendidas. O instante da seleção dentro
do intervalo do relógio e o atendimento pelo SO influenciam a duração
observada de uma fatia.

### 3.2. Programas utilizados

As demonstrações estão em [programas.c](../programas.c).

Na **demo de CPU**, o `init` imprime `O` e um filho imprime `I`. Os dois fazem
cálculo entre as impressões. O `init` repete isso 20 vezes, mata o filho e
depois se mata. Foram criados dois processos em cada execução. A saída do
console está sempre pronta no simulador, então essas escritas não bloqueiam.

Na **demo com bloqueio**, o `init` cria dois filhos que imprimem `O` e `I` e
fazem cálculo. O próprio `init` lê caracteres, bloqueando quando não existe
entrada. Quando retoma, imprime o caractere entre colchetes e volta à leitura.
Ao receber `q`, mata os filhos e se mata. Foram criados três processos por
execução: PID 1 é o leitor, PID 2 imprime `O` e PID 3 imprime `I`.

### 3.3. Entradas automáticas

Usei o [executor](../testes/executa.c) para evitar que os instantes de
entrada dependessem de digitação manual ou do tempo do computador. Ele
reutiliza a CPU e os dispositivos do simulador completo e insere os
caracteres pelo console, mantendo o tratamento normal de interrupções e E/S.

Nas seis execuções com bloqueio, usei o mesmo
[roteiro de entrada](../testes/entrada.txt):

| Contador global do simulador | Caractere |
|---:|:---:|
| 250.000 | `x` |
| 750.000 | `y` |
| 1.250.000 | `q` |

Cada evento insere somente o caractere indicado, sem newline adicional.
Os logs das seis execuções registraram esses mesmos três instantes. O leitor
concluiu três amostras de resposta em cada configuração, incluindo a retomada
para consumir `q`.

O contador do executor começa no boot e inclui os passos de atendimento de
interrupções externas. O tempo do SO começa quando o relógio é habilitado e
termina quando o `init` morre. O executor continua até o `halt`, incluindo a
impressão final; por isso, seu total de passos no `.log` é diferente do
`tempo_total` apresentado pelo kernel.

Executei as combinações com:

```bash
make -C T2/testes rodar-todos
```

O [script](../testes/rodar_todos.sh) altera as constantes em cópias temporárias
das fontes, compila cada combinação e salva a saída do console em `.txt` e
o registro da execução em `.log`. As fontes originais ficam preservadas.
Todas as 12 execuções chegaram ao `halt`; nenhuma atingiu o limite de
5.000.000 de passos do executor.

## 4. Resultados e análise

### 4.1. Demonstração de CPU

Em todas as seis execuções foram criados dois processos, o tempo ocioso foi
zero e não houve interrupção de console. A tabela mostra o tempo total,
as preempções e os atendimentos de syscall e relógio. Cada nome de política
é um link para o resultado completo daquela execução.

| Política | Quantum | Tempo total | Preempções | Letras `I` | Syscall (7) | Relógio (10) |
| --- | --- | --- | --- | --- | --- | --- |
| [RR](../metricas/cpu_rr_q2.txt) | 2 | 516.700 | 12 | 18 | 42 | 25 |
| [RR](../metricas/cpu_rr_q4.txt) | 4 | 512.186 | 6 | 19 | 43 | 25 |
| [RR](../metricas/cpu_rr_q8.txt) | 8 | 429.523 | 2 | 13 | 37 | 21 |
| [Prioridade](../metricas/cpu_prioridade_q2.txt) | 2 | 517.066 | 12 | 18 | 42 | 25 |
| [Prioridade](../metricas/cpu_prioridade_q4.txt) | 4 | 512.245 | 6 | 19 | 43 | 25 |
| [Prioridade](../metricas/cpu_prioridade_q8.txt) | 8 | 429.576 | 2 | 13 | 37 | 21 |

O aumento do quantum reduziu as preempções: de 12, com quantum 2, para 6,
com quantum 4, e 2, com quantum 8. Isso mostra o efeito de permitir que cada
processo execute mais tempo antes de voltar à fila.

As duas políticas tiveram as mesmas quantidades de preempções e de letras
impressas para cada quantum. Os tempos totais foram próximos. Esse resultado
é compatível com os dois processos consumirem suas fatias, sem bloqueios que
favoreçam um deles pela prioridade dinâmica. A igualdade de preempções
não demonstra que os valores internos de prioridade eram iguais em todos
os instantes.

O tempo total com quantum 8 foi menor, mas o volume de trabalho do filho
também mudou. O `init` imprimiu 20 letras `O` em todas as execuções; o filho
imprimiu 18, 19 e 13 letras `I`, respectivamente com quantums 2, 4 e 8.
O tempo em `EXECUTANDO` do filho no RR passou de 235.457 instruções, com
quantum 2, para 159.077, com quantum 8.

Assim, a redução do tempo total deve ser interpretada considerando que a
demonstração termina quando o `init` conclui seu trabalho e mata o filho.
Ela reúne o efeito de menos preempções e a diferença no trabalho executado
pelo filho até esse momento. Não foi isolado o custo de cada troca de processo.

Nenhum dos processos bloqueou, então todos os registros dessa demonstração
apresentaram `sem amostras` para resposta média.

### 4.2. Demonstração com bloqueio

Em todas as execuções foram criados três processos e recebidas três
interrupções de console. O tempo ocioso também foi zero: enquanto o leitor
esperava entrada, os filhos continuavam podendo executar.

| Política | Quantum | Tempo total | Preempções | Syscall (7) | Relógio (10) | Resposta média do leitor |
| --- | --- | --- | --- | --- | --- | --- |
| [RR](../metricas/bloqueio_rr_q2.txt) | 2 | 1.331.462 | 33 | 112 | 66 | 65.256 |
| [RR](../metricas/bloqueio_rr_q4.txt) | 4 | 1.371.462 | 17 | 117 | 68 | 131.923 |
| [RR](../metricas/bloqueio_rr_q8.txt) | 8 | 1.452.563 | 9 | 125 | 72 | 212.183 |
| [Prioridade](../metricas/bloqueio_prioridade_q2.txt) | 2 | 1.292.320 | 32 | 109 | 64 | 25.610 |
| [Prioridade](../metricas/bloqueio_prioridade_q4.txt) | 4 | 1.292.466 | 16 | 111 | 64 | 52.325 |
| [Prioridade](../metricas/bloqueio_prioridade_q8.txt) | 8 | 1.291.558 | 8 | 112 | 64 | 51.811 |

No RR, a resposta média do leitor aumentou de 65.256 para 131.923 e depois
212.183 instruções conforme o quantum passou de 2 para 4 e 8. O leitor entra
no final da fila ao desbloquear e pode esperar a passagem dos dois filhos
antes de voltar a executar.

Na política de prioridade, o leitor teve resposta média menor nos três
quantums. Como costuma bloquear cedo, seu valor numérico de prioridade tende
a ficar menor que o dos filhos. Isso permite selecioná-lo antes de processos
que estão à frente na fila. O processo corrente, porém, continua executando
até perder sua fatia ou bloquear.

A redução da resposta média foi calculada usando os valores impressos:

```text
reducao = (resposta_RR - resposta_prioridade) / resposta_RR * 100
```

| Quantum | Resposta RR | Resposta prioridade | Redução da média |
| --- | --- | --- | --- |
| 2 | 65.256 | 25.610 | 60,75% |
| 4 | 131.923 | 52.325 | 60,34% |
| 8 | 212.183 | 51.811 | 75,58% |

Esses percentuais se referem às três amostras de cada execução e às médias
inteiras apresentadas pelo SO.

Com prioridade, a resposta média de quantum 8 ficou próxima e ligeiramente
menor que a de quantum 4. Nesse roteiro, portanto, ela não cresceu de forma
estrita com o quantum. A resposta depende também da posição das chegadas
em relação à fatia em andamento e da sequência de seleções. A média de três
amostras não permite concluir que quantum 8 responderá melhor em outros
roteiros de entrada.

O tempo total da política de prioridade ficou próximo de 1,29 milhão de
instruções nas três configurações. No RR, aumentou de 1.331.462 para
1.452.563 instruções. Como `q` chega no mesmo instante e o `init` encerra a
demonstração depois de consumi-lo, o tempo total também reflete a espera
final do leitor pela CPU. O volume de trabalho feito pelos filhos até serem
mortos varia entre as execuções.

### 4.3. Tempos e entradas nos estados

O leitor não sofreu preempção em nenhuma das seis execuções com bloqueio.
Em cada uma, entrou quatro vezes em `PRONTO`, três em `BLOQUEADO` e quatro
em `EXECUTANDO`: uma seleção inicial e três retomadas após as entradas.
Os filhos não bloquearam e não tiveram amostras de resposta.

No quantum 4, o tempo total do leitor em `PRONTO` foi 396.570 instruções no
RR e 157.789 com prioridade. Esse tempo inclui a espera inicial após a
criação, além das esperas posteriores aos desbloqueios. Por isso, ele não
é exatamente três vezes a média de resposta.

Os registros também podem ter mais entradas em `PRONTO` do que em
`EXECUTANDO`. Por exemplo, o PID 2 no RR com quantum 2, na demo com bloqueio,
entrou 18 vezes em `PRONTO` e 17 em `EXECUTANDO`. Ele foi morto pelo `init`
enquanto estava pronto, antes de uma nova seleção.

O histórico de todos os processos está no Apêndice A.

### 4.4. Conferência das métricas

Conferi os seguintes relacionamentos nos registros das 12 execuções:

- A quantidade de registros é igual ao número de processos criados.
- A soma das preempções por processo é igual ao total global.
- Para cada processo terminado, a soma dos tempos em `PRONTO`, `BLOQUEADO`
  e `EXECUTANDO` é igual ao seu tempo de retorno.
- O tempo de retorno é igual ao instante do término menos o da criação.
- O instante de término do PID 1 é igual ao tempo total do SO.

Como exemplo, para o leitor no RR com quantum 4:

```text
tempo nos estados = 396.570 + 943.400 + 29.044 = 1.369.014
tempo de retorno = 1.371.462 - 2.448 = 1.369.014
```

Os vetores com atendimentos foram 7 (syscalls), 8 (console, somente na demo
com bloqueio) e 10 (relógio). Todos os demais vetores tiveram contagem zero
nas 12 execuções.

## 5. Limites dos experimentos

As conclusões se referem aos dois programas e ao roteiro de entrada usados.
A demo de CPU mantém fixo o trabalho do `init`, mas o filho executa até ser
morto. Na demo com bloqueio, a duração depende da chegada de `q` e da seleção
do leitor para consumi-lo. Portanto, as execuções não mantêm fixo o trabalho
total dos filhos.

Cada resultado com bloqueio contém três amostras de resposta. Não foram
medidas distribuições com diferentes roteiros ou mais processos. Além disso,
os quantums usam interrupções e as prioridades usam aritmética inteira,
produzindo discretização dos valores.

O acompanhamento do tempo pressupõe que o SO não passe vários intervalos
seguidos com interrupções desabilitadas. O dispositivo guarda uma interrupção
pendente, sem contar quantos reinícios ocorreram nesse período. Por isso,
mantive o intervalo de 20.000 instruções para comportar o atendimento do SO;
reduzi-lo exige conferir novamente a duração dos handlers.

O tempo ocioso foi zero em todos os casos. Essas execuções não exercitam o
cenário em que todos os processos vivos ficam bloqueados ao mesmo tempo.
Também não exercitam escrita bloqueada, pois o console do simulador está
sempre pronto para receber saída.

## 6. Conclusão

Nos cenários utilizados, aumentar o quantum reduziu o número de preempções
nas duas políticas. Na demo de CPU, RR e prioridade tiveram resultados
próximos, com as mesmas quantidades de preempções para cada configuração.
A diferença no trabalho do filho precisa ser considerada ao comparar os
tempos totais dessa demonstração.

Na demo com bloqueio, a política de prioridade respondeu ao leitor com
médias menores nos três quantums: reduções de aproximadamente 60,75%, 60,34%
e 75,58% em relação ao RR. O RR mostrou aumento da espera do leitor conforme
o quantum cresceu. A prioridade favoreceu o processo que bloqueava cedo,
mantendo a execução dos filhos entre as chegadas de entrada.

A coleta permitiu observar preempções, esperas, bloqueios e tempos de
retorno, mantendo as métricas mesmo após a morte dos processos. Os dados
das 12 execuções foram consistentes com as relações entre retorno, estados
e contadores globais.

## Apêndice A: histórico por processo

As tabelas abaixo reproduzem os tempos de retorno, as preempções e os
registros dos estados. Em cada coluna de estado, o formato é
**entradas / tempo em instruções**. `RR` identifica round-robin e `Prio`
identifica prioridade.

### A.1. Demonstração de CPU

PID 1 é o `init` e PID 2 é o filho. Todos tiveram zero bloqueios e zero
amostras de resposta.

| Política | Quantum | PID | Retorno | Preempções | Pronto | Bloqueado | Executando |
| --- | --- | --- | --- | --- | --- | --- | --- |
| RR | 2 | 1 | 514.252 | 6 | 7 / 245.344 | 0 / 0 | 7 / 268.908 |
| RR | 2 | 2 | 507.155 | 6 | 7 / 271.698 | 0 / 0 | 6 / 235.457 |
| RR | 4 | 1 | 509.738 | 3 | 4 / 242.755 | 0 / 0 | 4 / 266.983 |
| RR | 4 | 2 | 502.630 | 3 | 4 / 265.208 | 0 / 0 | 3 / 237.422 |
| RR | 8 | 1 | 427.075 | 1 | 2 / 161.374 | 0 / 0 | 2 / 265.701 |
| RR | 8 | 2 | 419.959 | 1 | 2 / 260.882 | 0 / 0 | 1 / 159.077 |
| Prio | 2 | 1 | 514.618 | 6 | 7 / 245.710 | 0 / 0 | 7 / 268.908 |
| Prio | 2 | 2 | 507.509 | 6 | 7 / 272.406 | 0 / 0 | 6 / 235.103 |
| Prio | 4 | 1 | 509.797 | 3 | 4 / 242.814 | 0 / 0 | 4 / 266.983 |
| Prio | 4 | 2 | 502.677 | 3 | 4 / 265.562 | 0 / 0 | 3 / 237.115 |
| Prio | 8 | 1 | 427.128 | 1 | 2 / 161.433 | 0 / 0 | 2 / 265.695 |
| Prio | 8 | 2 | 420.008 | 1 | 2 / 261.002 | 0 / 0 | 1 / 159.006 |

### A.2. Demonstração com bloqueio

PID 1 é o leitor, PID 2 imprime `O` e PID 3 imprime `I`. O leitor teve três
amostras de resposta em cada execução; suas médias estão na seção 4.2.
Os filhos tiveram zero amostras de resposta.

| Política | Quantum | PID | Retorno | Preempções | Pronto | Bloqueado | Executando |
| --- | --- | --- | --- | --- | --- | --- | --- |
| RR | 2 | 1 | 1.329.014 | 0 | 4 / 196.570 | 3 / 1.103.400 | 4 / 29.044 |
| RR | 2 | 2 | 1.319.457 | 17 | 18 / 673.528 | 0 / 0 | 17 / 645.929 |
| RR | 2 | 3 | 1.319.905 | 16 | 17 / 693.731 | 0 / 0 | 16 / 626.174 |
| RR | 4 | 1 | 1.369.014 | 0 | 4 / 396.570 | 3 / 943.400 | 4 / 29.044 |
| RR | 4 | 2 | 1.359.457 | 9 | 10 / 653.237 | 0 / 0 | 9 / 706.220 |
| RR | 4 | 3 | 1.359.905 | 8 | 9 / 741.911 | 0 / 0 | 8 / 617.994 |
| RR | 8 | 1 | 1.450.115 | 0 | 4 / 637.351 | 3 / 783.712 | 4 / 29.052 |
| RR | 8 | 2 | 1.440.550 | 5 | 6 / 659.100 | 0 / 0 | 5 / 781.450 |
| RR | 8 | 3 | 1.440.998 | 4 | 5 / 811.025 | 0 / 0 | 4 / 629.973 |
| Prio | 2 | 1 | 1.289.872 | 0 | 4 / 77.643 | 3 / 1.183.195 | 4 / 29.034 |
| Prio | 2 | 2 | 1.280.294 | 16 | 17 / 660.769 | 0 / 0 | 16 / 619.525 |
| Prio | 2 | 3 | 1.280.762 | 16 | 17 / 668.800 | 0 / 0 | 16 / 611.962 |
| Prio | 4 | 1 | 1.290.018 | 0 | 4 / 157.789 | 3 / 1.103.192 | 4 / 29.037 |
| Prio | 4 | 2 | 1.280.429 | 8 | 9 / 670.908 | 0 / 0 | 8 / 609.521 |
| Prio | 4 | 3 | 1.280.897 | 8 | 9 / 645.645 | 0 / 0 | 8 / 635.252 |
| Prio | 8 | 1 | 1.289.110 | 0 | 4 / 156.248 | 3 / 1.103.847 | 4 / 29.015 |
| Prio | 8 | 2 | 1.279.543 | 4 | 5 / 659.371 | 0 / 0 | 4 / 620.172 |
| Prio | 8 | 3 | 1.280.000 | 4 | 5 / 649.818 | 0 / 0 | 4 / 630.182 |

Os instantes de criação e término, a saída dos programas e todos os vetores
de interrupção estão nos arquivos completos de
[T2/metricas](../metricas/). A descrição dos comandos e do formato das
entradas está em [T2/testes/README.md](../testes/README.md).
