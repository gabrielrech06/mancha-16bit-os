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

## 7. Teste complementar com mais de um processo

### 7.1. Motivação e metodologia

Depois da apresentação, fiz um teste com 5 filhos executando a mesma
carga. A ideia foi conferir se cada filho mantém seus dados e seu contexto
quando a CPU alterna entre os processos e quando tem pouco espaço na memória.

O `init` cria 5 instâncias do mesmo executável e espera todos terminarem.
O executor envia as letras de `A` a `E` juntas pelo console no passo 600.000,
quando os filhos já estão bloqueados na leitura. O SO entrega as letras
na ordem da tabela de processos.

| Filho | PID | Soma inicial | Marca | Soma final |
|---|---:|---:|---|---:|
| A | 2 | 1.000 | `0x1234` | 1.072 |
| B | 3 | 3.000 | `0x2345` | 3.072 |
| C | 4 | 5.000 | `0x3456` | 5.072 |
| D | 5 | 7.000 | `0x4567` | 7.072 |
| E | 6 | 9.000 | `0x5678` | 9.072 |

Cada filho tem uma página de controle e usa as 4 rotinas de cálculo
do teste original, uma por página. São 6 rodadas de `A, B, A, C, A, D`.
O filho confere o retorno de cada chamada e mantém o identificador, a
soma, a marca e a contagem de rodadas na pilha de usuário e nos
registradores. No fim de cada rodada, compara as duas cópias. O Assembly
usa o índice da letra para calcular a soma inicial e a marca, e soma 72
ao valor inicial para conferir o resultado final. O script confere na
montagem que o controlador e as rotinas de chamadas de sistema cabem na
primeira página.

Para evitar que a preempção misture os caracteres dos marcadores, cada
filho de B a E espera o PID anterior terminar antes de imprimir. A espera
ocorre depois das 6 rodadas, então os cinco filhos disputam a CPU durante
a carga. Depois da espera, o filho reconfere as variáveis da pilha e os
registradores antes de anunciar o resultado e terminar.

Mantive o escalonador por prioridade, o quantum de 4 interrupções e o
intervalo de 20.000 instruções. Testei cada política com todos os quadros
disponíveis (33), com 16 e com 3, para comparar três níveis de pressão de
memória. O catálogo, a política e o limite são
configurados em cópias temporárias e cada rodada começa com uma imagem
nova do disco. Para reproduzir, rode na raiz do repositório.

```bash
bash T3/testes2/testar_t3_multiprocesso.sh
```

### 7.2. Pilhas e troca de contexto

- A **pilha virtual de usuário** pertence ao processo. É onde ficam as
  variáveis locais e endereços de retorno das chamadas. Os filhos usam
  os mesmos endereços virtuais, mapeados pelas suas próprias tabelas de
  páginas. A página de dados e pilha pode sair para o disco enquanto seu
  dono está fora da CPU.
- O **contexto persistente no PCB** fica no campo `quadro` da tabela de
  processos. São 16 palavras que incluem os registradores gerais, `bp`,
  `sp`, `ip`, `sr` e `pt`. O `pt` identifica a tabela de páginas que
  deve ser reativada junto com esse contexto.
- A **`pilha_sistema`** é compartilhada pelos atendimentos. O vetor define
  seu topo e a CPU empilha o quadro da interrupção em `pilha_sistema - 32`.
  Esse espaço volta a ser usado na próxima interrupção.
- A **`pilha_nucleo`** é a pilha separada que o SO usa na inicialização,
  na ociosidade e no encerramento.

Na troca de contexto, `salva_quadro()` copia o quadro temporário para
o PCB do processo interrompido. Depois da escolha do próximo processo,
`restaura_quadro()` copia o quadro do escolhido de volta para o mesmo
espaço na `pilha_sistema`. A ponte ajusta o `sp` para esse quadro e executa
`rete`, que restaura os registradores. É a sequência descrita na seção
sobre escalonamento da BIOS na documentação.

A `pilha_sistema` é utilizada apenas durante o atendimento das interrupções. 
As informações temporárias utilizadas pelas funções do kernel não precisam permanecer 
nessa pilha após o retorno da interrupção, enquanto o contexto de cada processo é preservado 
em seu PCB. As interrupções externas ficam desabilitadas durante o atendimento, evitando 
que outra interrupção externa reutilize a mesma pilha enquanto ela ainda está sendo utilizada.

### 7.3. Resultados

Nas 6 execuções, o console imprimiu os marcadores de `A OK` a `E OK`, em
ordem, e os 6 processos terminaram sem exceções inesperadas. O verificador
exige os campos obrigatórios das métricas e um registro por PID. Cada
filho sofreu preempções, voltou a executar e teve faltas atendidas. Os
totais batem com a soma por processo, e o total de faltas também bate com
o contador do vetor 5. As listas da tabela seguem a ordem de A a E.

| Política | Quadros | Preempções A-E | Faltas atendidas A-E | Faltas totais | Tempo total |
|---|---:|---|---|---:|---:|
| FIFO | 33 | 12 / 11 / 11 / 12 / 12 | 5 / 5 / 5 / 5 / 5 | 26 | 5.324.278 |
| LRU | 33 | 14 / 14 / 14 / 14 / 14 | 5 / 5 / 5 / 5 / 5 | 26 | 6.212.903 |
| FIFO | 16 | 18 / 17 / 17 / 19 / 18 | 54 / 53 / 53 / 58 / 53 | 273 | 7.757.764 |
| LRU | 16 | 26 / 25 / 26 / 26 / 26 | 83 / 82 / 82 / 85 / 82 | 416 | 10.967.068 |
| FIFO | 3 | 19 / 19 / 19 / 19 / 20 | 76 / 76 / 76 / 77 / 76 | 388 | 8.406.406 |
| LRU | 3 | 22 / 22 / 22 / 22 / 21 | 96 / 96 / 96 / 96 / 96 | 485 | 9.466.621 |

Com 33 quadros, as 26 faltas foram as primeiras cargas, uma do `init`
e cinco de cada filho. As posições verificadas no swap ficaram zeradas.
Com 16 quadros, o verificador aceita a marca do filho ou zero, pois sua
página de dados pode ficar na RAM. Com 3, exige as cinco marcas. Nas
rodadas com 16 e com 3 quadros, encontrei as marcas dos cinco filhos nos
respectivos setores, o que confirma que as páginas de dados e pilha
foram gravadas no disco.

Com 16 e 3 quadros, o FIFO teve menos faltas e terminou em menos instruções
que o LRU por envelhecimento. Ao reduzir de 16 para 3 quadros, as faltas
aumentaram nas duas políticas. No LRU, o tempo caiu de 10.967.068 para
9.466.621 instruções apesar do aumento de 416 para 485 faltas. O tempo
inclui o trabalho do SO, como a busca de vítimas, as transferências de
swap e a atualização das idades dos quadros ocupados a cada tique.
Os contadores coletados não medem o custo de cada uma dessas operações.

### 7.4. Conclusão e limites

Os 5 filhos chegaram às somas esperadas e mantiveram os valores conferidos na pilha 
e nos registradores depois de preempções, faltas de página e retomadas. Nos cenários 
com 16 e 3 quadros, também foi possível verificar a gravação das páginas de dados e 
pilha dos 5 filhos no swap.

Os resultados indicam que a utilização da `pilha_sistema` compartilhada não comprometeu a 
preservação do contexto dos processos nos cenários testados, pois cada processo possui seu 
próprio contexto armazenado no PCB e sua própria pilha virtual de usuário.

Para realizar os testes, não foram feitas alterações na lógica do kernel, da BIOS ou do simulador. 
Foram adicionados apenas os programas de teste, os scripts de execução e validação e as respectivas métricas.

Essa organização da pilha de sistema depende de não ocorrerem atendimentos aninhados que sobrescrevam informações 
ainda necessárias e de não haver funções do kernel que precisem permanecer suspensas entre trocas de contexto.