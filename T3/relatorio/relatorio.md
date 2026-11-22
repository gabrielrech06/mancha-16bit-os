# Relatório do T3: Parte III

## 1. Objetivo

Na Parte III, implementei duas políticas de substituição de páginas, FIFO e LRU por envelhecimento.
Comparei o número de faltas de página atendidas e o tempo de execução conforme reduzi a quantidade
de quadros disponíveis para processos de usuário, e também verifiquei o menor limite que permitiu concluir a carga de teste.
Os dados completos estão em [T3/metricas](../metricas/).

Todos os tempos são medidos em **instruções do simulador**.

## 2. Implementação

### 2.1. Gerenciador de quadros

Cada processo tem uma tabela de páginas própria e começa a executar no endereço
virtual 0. Na criação, o SO reserva um quadro para dados e pilha. As
entradas de código começam ausentes e são preenchidas conforme a CPU tenta
buscar instruções. Cada página de código ocupa um setor, lido para um quadro
de 512 bytes. A tabela é atualizada depois que a leitura termina e a execução
retoma a partir da instrução que causou a falta. [memoria_processo.c](../memoria_processo.c) e [kernel.c](../kernel.c)

O gerenciador reserva os quadros ocupados pela BIOS, pelo kernel e pelas
pilhas do SO. A MMU endereça 1 MiB de memória física, mas a BIOS de disco
recebe um endereço de 16 bits. Por isso, o conjunto de quadros candidatos
fica nos primeiros 64 KiB. Para cada quadro ocupado, o SO guarda o PID,
um ponteiro para a entrada da tabela de páginas e, para dados e pilha, o
setor de troca. [quadros.c](../quadros.c)

Quando falta um quadro livre, o SO escolhe uma vítima. Páginas modificadas
(tipo 3) são gravadas no disco antes do reaproveitamento. Páginas de código
(tipo 1) e páginas limpas (tipo 2) já tem uma cópia no disco e podem ser
descartadas. O SO então marca a entrada antiga como ausente na tabela do
dono original. Durante a execução, os dados e a pilha do processo atual
ficam protegidos da substituição. Se os dados de outro processo saíram da
RAM, o SO os restaura antes de voltar a executá-lo. [quadros.c](../quadros.c) e [disco.c](../disco.c)

### 2.2. FIFO

Usei uma fila com os quadros ocupados, na ordem em que foram reservados.
Cada nova ocupação entra no final. Ao substituir uma página, o FIFO escolhe
o primeiro quadro da fila que pode ser substituído. Acessar uma página que já está na RAM
mantém sua posição na fila. [quadros.c](../quadros.c)

### 2.3. LRU por envelhecimento

Usei um contador de 8 bits por quadro. A cada interrupção do relógio, o SO
desloca o contador um bit para a direita. Se o bit de acesso da entrada
estiver ligado, o SO coloca um `1` no bit mais alto do contador e limpa o
bit de acesso para o próximo intervalo. Assim, os acessos mais recentes tem mais peso, 
e a vítima é o quadro com o menor contador entre os que podem ser substituídos.
Em caso de empate, vale a ordem da fila do FIFO. [quadros.c](../quadros.c)

### 2.4. Coleta das métricas

Acrescentei `faltas_atendidas` ao histórico de cada processo. O SO incrementa
esse contador quando consegue carregar a página de código que causou a
interrupção 5. O contador do vetor 5 também inclui faltas que terminam em
erro. Quando o `init` morre, o SO imprime o total de faltas atendidas,
a contagem por processo e o tempo total. O tempo é medido pelo relógio
desde sua inicialização até a morte do `init` e inclui o trabalho do SO
no atendimento às faltas. [kernel.c](../kernel.c) e [ponte.asm](../ponte.asm)

## 3. Configurações e metodologia

### 3.1. Parâmetros

Mantive os seguintes valores nas 16 execuções:

| Parâmetro | Valor |
|---|---:|
| Escalonador | Prioridade dinâmica |
| Quantum | 4 interrupções |
| Intervalo do relógio | 20.000 instruções |
| Tamanho de cada página | 512 bytes |
| Processos criados | 1 |
| Páginas de código da carga | 5 |
| Páginas de dados e pilha | 1 |

Executei as duas políticas com os limites de quadros `0`, `8`, `6`, `5`, `4`, `3`, `2` e `1`.
O limite `0` usa toda a capacidade disponível, que nessa imagem do SO foi de 33 quadros.

### 3.2. Programa utilizado

O programa de teste substitui o `init` na imagem de disco usada nas
medições. A primeira página de código tem o controlador e as rotinas
de chamada de sistema. As outras quatro páginas contêm as rotinas
`A`, `B`, `C` e `D`. O controlador repete 12 vezes a sequência
`A, B, A, C, A, D`, retornando à página inicial entre chamadas.
Assim, cada rodada acessa todas as páginas de código e passa pela página de
`A` mais vezes que pelas páginas das outras três rotinas.
[carga.c](../testes/carga.c) e [paginas.asm](../testes/paginas.asm)

Cada rotina executa um laço com 11.000 iterações de duas instruções.
Isso mantém o processo na página por tempo suficiente para que ao menos
uma interrupção do relógio possa registrar o acesso. No fim das 72 chamadas,
o controlador confere a soma dos retornos, imprime `OK` se ela vale 144 e termina.

### 3.3. Execução automática

Rodei a comparação com o seguinte comando na raiz do repositório:

```bash
make -C T3 comparar
```

O script confere a posição das rotinas nas cinco páginas, monta uma cópia
do SO para cada configuração e usa uma cópia nova da imagem de disco a
cada rodada. Reaproveitei o executor do T2 com a opção `--disco` e sem
entrada de teclado. Para considerar a carga concluída, a saída deve conter
`OK` e o resumo final de métricas, sem diagnóstico de exceção.
[rodar_comparacao.sh](../testes/rodar_comparacao.sh) e [executa.c](../../T2/testes/executa.c)

## 4. Resultados e análise

### 4.1. Comparação dos limites

| Quadros disponíveis | Faltas atendidas FIFO | Faltas atendidas LRU | Tempo FIFO | Tempo LRU | Resultado das duas políticas |
|---:|---:|---:|---:|---:|---|
| 33 (limite 0) | 5 | 5 | 1.897.794 | 1.965.301 | Concluiu |
| 8 | 5 | 5 | 1.897.794 | 1.965.301 | Concluiu |
| 6 | 5 | 5 | 1.897.794 | 1.965.301 | Concluiu |
| 5 | 61 | 38 | 2.286.650 | 2.200.762 | Concluiu |
| 4 | 73 | 52 | 2.367.862 | 2.290.430 | Concluiu |
| 3 | 109 | 144 | 2.610.138 | 2.919.123 | Concluiu |
| 2 | 145 | 145 | 2.849.467 | 2.891.712 | Concluiu |
| 1 | 0 | 0 | 20.749 | 20.749 | Terminou por exceção |

Com 6 quadros, o conjunto inteiro coube na memória. As 5 faltas correspondem à primeira carga de cada página de código.
Aumentar o limite para 8 ou 33 quadros produziu o mesmo resultado em cada política.
[Resumo gerado pelo script](../metricas/resumo.md)

### 4.2. Efeito da substituição

Com 5 quadros, o LRU atendeu 38 faltas contra 61 do FIFO, uma redução de 37,7%.
Com 4 quadros, atendeu 52 contra 73, uma redução de 28,8%.
Com 3 quadros, o FIFO teve menos faltas, 109 contra 144 do LRU.

O resultado com 3 quadros depende da forma de registrar os acessos.
O controlador roda por pouco tempo entre chamadas longas. Se a chamada
seguinte causar uma falta antes do próximo tique, um acesso recente ao
controlador pode ainda estar ausente do contador usado para escolher a
vítima.

Com 2 quadros, dados e pilha ocupam 1 quadro e o código usa o outro.
As 72 chamadas alternam esse único quadro entre o controlador e a rotina chamada.
Contando a primeira carga do controlador, são `1 + 72 × 2 = 145` faltas.
Com 1 quadro, a primeira busca de código já falha, pois o único quadro está ocupado pelos dados e pela pilha do processo atual.
O vetor 5 conta 1 interrupção e `faltas_atendidas` fica em 0.
**O menor limite que permitiu concluir esta carga foi de 2 quadros.**

### 4.3. Tempo de execução

Com 4 e 5 quadros, o LRU atendeu menos faltas e terminou em menos instruções.
Com 3, o FIFO terminou 308.985 instruções antes do LRU.
Com 6 ou mais, os dois atenderam 5 faltas, mas o LRU levou 67.507 instruções a mais.
Nesse caso, a carga cabe na memória e o envelhecimento ainda percorre os quadros ocupados a cada tique.
O tempo total inclui tanto esse trabalho quanto o atendimento das interrupções e as leituras de disco
necessárias para carregar o código.

No LRU, a rodada com 2 quadros atendeu 1 falta a mais que a de 3 quadros e terminou 27.411 instruções antes.
A quantidade de quadros ocupados também afeta o trabalho das buscas e da amostragem feita pelo kernel.
A comparação mede o custo total da execução, incluindo esses efeitos.

## 5. Limites dos experimentos

Usei uma carga fixa com um processo e mantive o intervalo do relógio em
20.000 instruções. A comparação vale para esse padrão de acessos e para
esse período de amostragem. Com outro período, a escolha das vítimas no
LRU pode mudar, assim como o custo de atualizar os contadores.

Como os dados e a pilha do único processo ficam protegidos, as substituições
medidas envolvem páginas de código. A demo também mantém o tempo ocioso em
0. Os experimentos medem o carregamento de código por demanda, sem o
custo de gravar páginas modificadas de outros processos no disco.

## 6. Conclusão

Para a carga usada, 6 quadros foram suficientes para manter todas as
páginas na RAM e 2 foram suficientes para concluir com substituição.
O LRU por envelhecimento reduziu faltas e tempo com 4 e 5 quadros.
Com 3 quadros, o FIFO teve menos faltas e terminou antes. A contagem de
faltas mostra o efeito das escolhas de substituição, enquanto o tempo em
instruções inclui também o custo de manter cada política.
