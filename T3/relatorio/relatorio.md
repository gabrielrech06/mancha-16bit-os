# Relatório do T3: Memória Virtual e Substituição de Páginas

## 1. Introdução

Esse relatório documenta a implementação da gerência de memória paginada no T3, incluindo carregamento de código sob demanda, troca de páginas de dados em disco (*swap*), políticas de substituição FIFO e LRU por envelhecimento e tratamento de acessos inválidos à memória. Também apresenta a avaliação experimental sob três cenários: variação do limite de quadros em processo único, execução concorrente com múltiplos processos sob pressão de memória e tratamento de falha de acesso a memória não mapeada.

Todos os tempos reportados estão expressos em **instruções do simulador**. Os registros completos das execuções estão em [metricas/](../metricas/), [metricas2/](../metricas2/) e [metricas3/](../metricas3/).

## 2. Implementação

### 2.1. Gerenciador de quadros e memória de processos

O gerenciador de quadros ([quadros.c](../quadros.c)) reserva os quadros ocupados pela BIOS, pelo vetor de interrupções, pela imagem do kernel (até `fim_imagem_so`) e pelas pilhas do SO (quadros 104 a 119). Como a BIOS de disco aceita endereços físicos de 16 bits, apenas os primeiros 64 KiB (quadros 0 a 127) são usados para alocação a processos de usuário, o que disponibiliza até 33 quadros livres nessa imagem do SO. Uma constante de compilação (`LIMITE_QUADROS_USUARIO`) permite restringir esse teto nos experimentos. O valor `0` utiliza toda a capacidade disponível.

Para cada quadro endereçável pelo disco, o vetor `donos_quadros` mantém o mapeamento reverso: PID proprietário, ponteiro para a entrada correspondente na tabela de páginas, setor de troca e contador de idade. Na criação de um processo ([memoria_processo.c](../memoria_processo.c)), aloca-se apenas um quadro zerado para dados e pilha (entrada 128, endereços virtuais `0x0000` a `0x01FF`, inicialmente marcada como modificada (tipo 3). As entradas de código permanecem ausentes e são carregadas setor a setor (512 bytes por página) sob demanda na primeira busca de instrução, sendo marcadas como somente leitura (tipo 1) somente após a conclusão da leitura em disco.

Quando não tem quadros livres, `quadros_reserva()` escolhe uma vítima elegível, grava páginas modificadas (tipo 3) no respectivo setor da área de troca (face 1, trilha 0 em [disco.c](../disco.c)), invalida a entrada antiga na tabela do dono e reutiliza o quadro. Páginas de código (tipo 1) e de dados limpos (tipo 2) são descartadas diretamente por já possuírem cópia em disco. Duas proteções impedem substituições inseguras:

- a página de dados e pilha do processo em execução (`pid_dados_protegidos`) não pode ser removida da RAM. Se a página de dados de outro processo tiver sido enviada ao disco, `so_escalona()` a restaura como limpa (tipo 2) via `memoria_restaura_dados()` antes de devolvê-lo à CPU;
- em instruções que cruzam fronteira de página, o parâmetro `preservada` impede que a página do *opcode* seja escolhida como vítima durante a carga da página seguinte.

### 2.2. Políticas de substituição

As duas políticas foram implementadas em [quadros.c](../quadros.c) sobre a mesma fila `fila_quadros`, que registra os quadros ocupados por ordem de alocação:

- **FIFO**: percorre `fila_quadros` do início ao fim e seleciona o primeiro quadro elegível. Acessos subsequentes a uma página residente não alteram sua posição.
- **LRU por envelhecimento**: associa um contador de 8 bits sem sinal (`idade`) a cada quadro. A cada interrupção do relógio (`quadros_envelhece()`), o contador é deslocado um bit à direita; caso o bit de acesso (`0x2000`) da entrada esteja ativo, o bit mais significativo (`0x80`) é ligado e o bit de acesso é zerado para o próximo intervalo. Na substituição, escolhe-se o quadro elegível de menor `idade`, desempatando pela ordem da fila FIFO.

### 2.3. Tratamento de exceções, contexto e métricas

Em [kernel.c](../kernel.c), `so_pagina_ausente()` atende faltas do vetor 5 apenas quando originadas em modo usuário na busca de uma página dentro dos limites do binário (`pagina < p->paginas_codigo`), ajustando o `ip` salvo para o início da instrução (`ip_inicio`) e incrementando `faltas_atendidas`. Faltas de dados, acessos de código fora do binário e falhas de alocação ou leitura seguem para `so_excecao_e_escalona()`, que imprime o diagnóstico e encerra o processo faltoso (ou aborta o SO caso a falha ocorra em modo supervisor).

O contexto de cada processo (16 palavras, incluindo `sp`, `ip`, `sr` e `pt`) é salvo e restaurado no PCB via `salva_quadro()` e `restaura_quadro()`, enquanto a `pilha_sistema` é usada apenas de forma transitória durante o atendimento das interrupções, com interrupções externas desabilitadas. Isso pressupõe ausência de atendimentos aninhados e de funções do kernel suspensas entre trocas de contexto.

As métricas reutilizam a infraestrutura do T2 ([kernel.c](../kernel.c) e [ponte.asm](../ponte.asm)), acrescida de `faltas_atendidas` por processo e no resumo global. Enquanto o contador do vetor 5 soma todas as interrupções de página ausente (inclusive fatais), `faltas_atendidas` contabiliza apenas as cargas concluídas com sucesso. O `tempo_total` é medido pelo relógio do SO desde sua inicialização até a morte do `init` (PID 1), incluindo o trabalho do kernel.


## 3. Metodologia e resultados experimentais

Os três experimentos usaram o escalonador por prioridade dinâmica, *quantum* de 4 interrupções, intervalo de relógio de 20.000 instruções e páginas de 512 bytes. Todas as rodadas foram executadas de forma automatizada com o executor sem interface do T2 ([executa.c](../../T2/testes/executa.c)), sempre a partir de uma cópia limpa da imagem de disco, sem alterações na lógica do kernel, da BIOS ou do simulador.

### 3.1. Substituição de páginas sob variação de quadros (processo único)

**Objetivo e metodologia.** Comparar FIFO e LRU por envelhecimento em número de faltas atendidas e tempo total conforme se reduz a memória disponível, identificando o limite mínimo de quadros que permite concluir a carga.

O programa de teste substitui o `init` no disco e ocupa 5 páginas de código e 1 página de dados e pilha ([carga.c](../testes/carga.c) e [paginas.asm](../testes/paginas.asm)). A página 0 contém o controlador e as chamadas de sistema; as páginas 1 a 4 abrigam as rotinas `A`, `B`, `C` e `D`. O controlador executa 12 rodadas da sequência `A, B, A, C, A, D` (72 chamadas no total), tornando `A` mais frequente que as demais. Cada rotina executa um laço de 11.000 iterações (duas instruções por iteração) para atravessar ao menos um intervalo de relógio e permitir a amostragem do bit de acesso. Ao final, confere a soma dos retornos (144) e imprime `OK`.

As duas políticas foram executadas com os limites `0` (33 quadros disponíveis), `8`, `6`, `5`, `4`, `3`, `2` e `1`. O script [rodar_comparacao.sh](../testes/rodar_comparacao.sh) verifica o posicionamento das rotinas nas cinco páginas antes de rodar as 16 configurações e exige `OK` e métricas completas sem diagnósticos de exceção. Para reproduzir a partir da raiz do repositório:

```bash
make -C T3 comparar
```

**Resultados e análise.** Os resultados consolidados ([resumo.md](../metricas/resumo.md)) aparecem na tabela abaixo:

| Quadros disponíveis | Faltas atendidas (FIFO) | Faltas atendidas (LRU) | Tempo total (FIFO) | Tempo total (LRU) | Resultado |
|---:|---:|---:|---:|---:|---|
| 33 (limite 0) | 5 | 5 | 1.897.794 | 1.965.301 | Concluiu |
| 8 | 5 | 5 | 1.897.794 | 1.965.301 | Concluiu |
| 6 | 5 | 5 | 1.897.794 | 1.965.301 | Concluiu |
| 5 | 61 | 38 | 2.286.650 | 2.200.762 | Concluiu |
| 4 | 73 | 52 | 2.367.862 | 2.290.430 | Concluiu |
| 3 | 109 | 144 | 2.610.138 | 2.919.123 | Concluiu |
| 2 | 145 | 145 | 2.849.467 | 2.891.712 | Concluiu |
| 1 | 0 | 0 | 20.749 | 20.749 | Terminou por exceção |

- **Capacidade suficiente (≥ 6 quadros):** o conjunto completo (5 páginas de código + 1 de dados e pilha) cabe na RAM, gerando apenas as 5 faltas compulsórias iniciais. Mesmo sem substituições, o LRU gastou 67.507 instruções a mais devido à varredura dos quadros ocupados a cada tique do relógio.
- **Pressão moderada (4 e 5 quadros):** o LRU aproveitou a maior frequência de `A` e da página de controle, reduzindo as faltas em 37,7% com 5 quadros (38 contra 61) e em 28,8% com 4 quadros (52 contra 73), terminando também em menos instruções em ambos os casos.
- **Inversão com 3 quadros:** o FIFO teve menos faltas (109 contra 144) e concluiu 308.985 instruções antes do LRU. Como o controlador executa por pouco tempo entre chamadas longas, uma falta causada pela próxima rotina pode ocorrer antes do tique seguinte, deixando o acesso recente ao controlador ainda sem registro no contador de idade no momento da escolha da vítima.
- **Limite mínimo:** com 2 quadros, 1 fica reservado a dados/pilha e o outro alterna entre o controlador e cada rotina chamada nas 72 invocações, resultando exatamente em `1 + 72 × 2 = 145` faltas nas duas políticas. No LRU, 2 quadros terminaram 27.411 instruções antes de 3 quadros apesar de 1 falta a mais, possivelmente devido ao menor custo das varreduras do kernel com menos quadros ocupados. Com 1 quadro, a própria busca inicial de código falha porque o único quadro pertence aos dados/pilha do processo atual (1 interrupção no vetor 5 e `faltas_atendidas = 0`). **O menor limite funcional para esta carga foi de 2 quadros.**


### 3.2. Execução concorrente com múltiplos processos e *swap*

**Objetivo e metodologia.** Verificar a integridade da pilha de usuário, dos registradores e do mecanismo de *swap* de dados quando múltiplos processos disputam a CPU e a memória sob diferentes níveis de pressão, mantendo `pilha_sistema` compartilhada.

Neste cenário ([testes2/](../testes2/)), o `init` cria 5 instâncias do mesmo programa filho (PIDs 2 a 6) e aguarda o término de todas. No passo 600.000, quando os filhos estão bloqueados aguardando entrada, o executor envia as letras `A` a `E` pelo console, entregues na ordem da tabela de processos. Cada filho deriva da letra sua soma inicial (de 1.000 a 9.000, em incrementos de 2.000) e uma marca única de identificação (`0x1234` a `0x5678`, em incrementos de `0x1111`), armazenando letra, soma, marca e rodadas restantes tanto na pilha de usuário quanto nos registradores.

Cada filho executa 6 rodadas da sequência `A, B, A, C, A, D` (usando as mesmas 4 rotinas de cálculo em páginas separadas), conferindo a consistência entre pilha e registradores ao fim de cada rodada. Somente após concluir o cálculo, os filhos `B` a `E` aguardam o término do PID anterior para evitar intercalação na escrita dos marcadores finais (`A OK` a `E OK`), reconferindo pilha, registradores e soma final (`soma inicial + 72`) antes de encerrar.

Foram testadas FIFO e LRU com 33 (limite `0`), 16 e 3 quadros. Além de validar saída, contadores e consistência das métricas, o script inspeciona diretamente na imagem de disco os setores de troca dos PIDs 2 a 6 (deslocamento 506, onde fica a marca em `bp-6`) para confirmar a ocorrência de *swap*. Para reproduzir:

```bash
bash T3/testes2/testar_t3_multiprocesso.sh
```

**Resultados e análise.** Em todas as 6 execuções ([metricas2/](../metricas2/), [resumo.md](../metricas2/resumo.md)), o console imprimiu `A OK` a `E OK` na ordem esperada e todos os 6 processos terminaram sem exceções, com os totais de faltas coincidindo com a soma por processo e com o contador do vetor 5:

| Política | Quadros | Preempções (A–E) | Faltas atendidas (A–E) | Faltas totais | Tempo total |
|---|---:|---|---|---:|---:|
| FIFO | 33 | 12 / 11 / 11 / 12 / 12 | 5 / 5 / 5 / 5 / 5 | 26 | 5.324.278 |
| LRU | 33 | 14 / 14 / 14 / 14 / 14 | 5 / 5 / 5 / 5 / 5 | 26 | 6.212.903 |
| FIFO | 16 | 18 / 17 / 17 / 19 / 18 | 54 / 53 / 53 / 58 / 53 | 273 | 7.757.764 |
| LRU | 16 | 26 / 25 / 26 / 26 / 26 | 83 / 82 / 82 / 85 / 82 | 416 | 10.967.068 |
| FIFO | 3 | 19 / 19 / 19 / 19 / 20 | 76 / 76 / 76 / 77 / 76 | 388 | 8.406.406 |
| LRU | 3 | 22 / 22 / 22 / 22 / 21 | 96 / 96 / 96 / 96 / 96 | 485 | 9.466.621 |

- **Preservação de contexto e *swap*:** todos os filhos sofreram múltiplas preempções, faltas de página e retomadas sem corrupção de variáveis locais ou registradores, confirmando o isolamento via PCB e tabelas de páginas individuais mesmo com a `pilha_sistema` compartilhada. Com 33 quadros, houve apenas as 26 cargas iniciais (1 do `init` e 5 por filho) e os setores de troca permaneceram zerados. Com 16 e 3 quadros, todas as cinco marcas (`0x1234` a `0x5678`) foram encontradas nos respectivos setores do disco, comprovando a gravação e posterior restauração das páginas de dados e pilha.
- **Desempenho sob concorrência:** com 16 e 3 quadros, o FIFO obteve menos faltas e menor tempo total que o LRU por envelhecimento. No LRU, a redução de 16 para 3 quadros elevou as faltas totais (416 para 485), mas reduziu o tempo total de 10.967.068 para 9.466.621 instruções, comportamento coerente com o fato de `tempo_total` agregar o custo das varreduras de envelhecimento, busca de vítimas e transferências de *swap*, que não são medidos separadamente pelos contadores atuais.

### 3.3. Tratamento de acesso inválido à memória

**Objetivo e metodologia.** Verificar o isolamento de falhas de memória em modo usuário: encerrar apenas o processo faltoso quando a exceção ocorre em um filho e conduzir o encerramento ordenado do SO quando a mesma falha ocorre no `init`.

O teste ([testes3/](../testes3/)) executa com a configuração padrão do T3 (LRU por envelhecimento e 33 quadros). O `init` cria um filho (PID 2) e bloqueia aguardando seu término. O filho tenta ler o endereço virtual de dados `0x0200`, correspondente à entrada 129 da tabela (segunda página de dados, não mapeada). Após o SO encerrar o filho e desbloquear o `init`, este valida o retorno da espera, imprime `OK` e executa a mesma leitura inválida em `0x0200`. Para reproduzir:

```bash
bash T3/testes3/testar_segfault.sh
```

Em modo paginado, o acesso a uma página de dados ausente dispara o vetor 5 ([cpu.c](../../simulador_completo/src/cpu.c)). Como `so_pagina_ausente()` resolve apenas faltas de busca de código dentro do binário, a falta de dados é redirecionada a `so_excecao_e_escalona()` ([kernel.c](../kernel.c)), produzindo o efeito equivalente a um *segmentation fault*. O vetor 1 (proteção), em modo paginado, só seria acionado por escrita de usuário em página de dados presente e marcada como somente leitura (mapeamento que não é utilizado no T3 e fica fora do escopo desse teste).

**Resultados e análise.** O console registrou a sequência esperada ([metricas3/](../metricas3/)):

```text
T3: excecao 5 (pagina ausente) pid=2 ip salvo=0x0004
OK
T3: excecao 5 (pagina ausente) pid=1 ip salvo=0x0044
```

Os valores de `ip salvo` correspondem às instruções imediatamente posteriores às duas leituras em `0x0200` (o `ip` já avançou na busca da instrução). As métricas da execução foram:

| Métrica | Resultado |
|---|---:|
| Processos terminados | 2 |
| Interrupções do vetor 1 | 0 |
| Interrupções do vetor 5 | 4 |
| Faltas de código atendidas | 2 |
| Faltas de dados fatais | 2 |
| Término do filho (relógio do SO) | 45.080 |
| Término do `init` / tempo total do SO | 55.927 |
| Contador do simulador no `HALT` | 277.610 |

Cada processo teve uma falta legítima ao carregar sua primeira página de código e uma falta fatal ao ler `0x0200`. O histórico do `init` registrou uma entrada em bloqueado e duas em executando, confirmando que a morte do filho por exceção não afetou o processo pai. Com a falha subsequente do `init`, o SO finalizou as métricas e executou `HALT` normalmente (a diferença para os 277.610 passos do simulador corresponde às instruções executadas fora da janela do relógio do SO, como a impressão das métricas finais).

## 4. Limitações e conclusão

As medições de desempenho dependem do padrão de acesso adotado e do período de amostragem do relógio (20.000 instruções), que influencia tanto a precisão das idades no LRU quanto o custo das varreduras periódicas. No experimento de processo único, como dados e pilha do processo corrente permanecem protegidos e não há tempo ocioso, as substituições exercitam apenas páginas de código; o custo de *swap* de páginas modificadas só aparece no cenário multiprocesso. Por fim, o experimento de exceção valida a leitura em página de dados ausente (vetor 5), não cobrindo violação de escrita em página somente leitura (vetor 1).

Os resultados mostram que a paginação sob demanda, o *swap* em disco e o tratamento de acessos inválidos operam de forma consistente tanto em processo único quanto sob concorrência e forte restrição de memória. Na comparação entre políticas, o LRU por envelhecimento reduziu faltas e tempo com 4 e 5 quadros no processo único, enquanto o FIFO teve melhor desempenho quando o espaço ficou mais restrito (3 quadros) ou sob alta contenção multiprocesso, evidenciando o impacto combinado entre a granularidade da amostragem e o custo de manutenção dos contadores de idade.