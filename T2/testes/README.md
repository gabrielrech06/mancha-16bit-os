# Execuções do T2

Executa um `.mob` sem a interface em curses. O programa `executa.c` é compilado
pelo GCC e reutiliza `cpu.c`, `dispositivos.c`, `memoria.c`,
`objeto.c` e `instrucao.c` do simulador completo. O kernel do `.mob` continua
executando no processador Mancha.

## Compilar

Na raiz do projeto:

```bash
make -C T2
make -C T2/testes
mkdir -p T2/metricas
```

O primeiro comando compila o kernel e os programas com as constantes atuais.
O segundo compila a ferramenta `T2/testes/bin/executa`.

## Uma execução com bloqueio

Com `DEMO_BLOQUEIO`, prioridade e quantum 4 selecionados nos arquivos do T2:

```bash
./T2/testes/bin/executa T2/t2.mob \
    --entrada T2/testes/entrada.txt \
    --saida T2/metricas/bloqueio_prioridade_q4.txt \
    2> T2/metricas/bloqueio_prioridade_q4.log
```

- `.txt`: saída completa do console, incluindo as métricas finais do kernel.
- `.log`: caminho do programa, roteiro, limite, instante de cada entrada e resultado.
- O executor para quando a CPU executa `halt`, após a impressão das métricas.
- `--saida` e o redirecionamento do log sobrescrevem arquivos existentes.
- As pastas de destino precisam existir.

## Formato do roteiro

```text
# instruções desde o boot e caractere a inserir
250000 x
750000 y
1250000 q
```

O número é o valor de `cpu_num_instrucoes()`, contado desde o boot, antes do
próximo passo da CPU. O contador inclui os atendimentos de interrupções
externas, assim como no simulador completo. Quando ele chega ao instante
indicado, o executor chama `console_poe_entrada()`. O dispositivo passa a ter
entrada disponível e uma interrupção pendente; o SO atende quando as
interrupções estão habilitadas. O executor não força desbloqueio ou seleção
de processos.

Esse contador é diferente do `tempo_total` impresso pelo SO: as métricas do SO
começam quando o relógio é habilitado e terminam na morte do `init`. O contador
do executor começa no boot e inclui também a impressão final.

Cada linha insere **somente um byte**, sem adicionar newline. Para representar
caracteres especiais, use `\n` (newline), `\t` (tab), `\r` (CR), `\s` (espaço)
ou `\\` (barra invertida). Caracteres visíveis devem ser ASCII.

Linhas vazias e comentários iniciados por `#` são permitidos, assim como
comentários depois do caractere. Os instantes devem estar em ordem crescente;
empates são permitidos e preservam a ordem das linhas. O roteiro aceita até
256 caracteres no total, para que não ocorra descarte por falta de espaço na
fila de entrada do dispositivo, mesmo sem consumo pelo programa.

## Uma execução com CPU

Selecione `DEMO_CPU`, compile o T2 e execute sem `--entrada`:

```bash
./T2/testes/bin/executa T2/t2.mob \
    --saida T2/metricas/cpu_prioridade_q4.txt \
    2> T2/metricas/cpu_prioridade_q4.log
```

Ao mudar manualmente a demonstração, o escalonador
ou o quantum, execute `make -C T2` novamente e use o nome correspondente para
os arquivos de saída. Confira a configuração impressa no início das métricas.
Use o mesmo roteiro nas seis execuções da demonstração com bloqueio.

## Limite e resultados

O limite padrão é 5.000.000 de instruções/passos. Ele inclui a impressão final.
Pode ser alterado com `--limite N`, sendo `N` um inteiro positivo. Os instantes
do roteiro precisam ser menores que esse limite.

Os códigos de saída são:

| Código | Resultado |
|---|---|
| 0 | A CPU executou `halt` e todas as entradas previstas foram inseridas |
| 1 | Erro de argumentos, arquivos, formato de entrada ou gravação |
| 2 | O limite foi atingido sem `halt` |
| 3 | A CPU executou `halt` antes de inserir todas as entradas previstas |

Nos casos 2 e 3, a saída já produzida fica disponível, mas o log identifica a
execução como incompleta. Inserir uma entrada não garante que o processo a
consumiu: confira os caracteres ecoados e as métricas no `.txt`.

A saída é copiada para o arquivo durante a execução, portanto não fica limitada
aos últimos bytes mantidos pela janela do console.

## Rodar as 12 combinações

```bash
make -C T2/testes rodar-todos
```

O script `rodar_todos.sh` executa as duas demonstrações (`cpu` e `bloqueio`),
com os dois escalonadores (`rr` e `prioridade`) e os quantums 2, 4 e 8.

Ele copia as fontes para uma pasta temporária e troca as constantes somente
nessas cópias. Compila um `.mob` para cada rodada usando a BIOS, a ponte e o
compilador do projeto. As fontes originais e `T2/t2.mob` ficam preservados.
As cópias temporárias são removidas ao terminar.

São salvos 12 arquivos `.txt` e 12 `.log` em `T2/metricas/`, por exemplo:

```text
cpu_rr_q2.txt
cpu_rr_q2.log
bloqueio_prioridade_q8.txt
bloqueio_prioridade_q8.log
```

O comando sobrescreve resultados anteriores com os mesmos nomes. Todas as
rodadas com bloqueio usam `entrada.txt`; as rodadas de CPU não recebem
entrada. O script para no primeiro erro e confere a configuração impressa e
a presença do resumo final em cada resultado.
