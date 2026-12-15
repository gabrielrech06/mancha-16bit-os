# Sistema Operacional no Processador Mancha

Implementação de um sistema operacional didático em **C** e **Assembly** para o **Mancha**, uma arquitetura simulada de 16 bits com modos usuário/supervisor, interrupções, dispositivos de E/S, disco e paginação por hardware.

O projeto foi desenvolvido ao longo de 3 etapas na disciplina de **Sistemas Operacionais**, evoluindo de uma extensão no hardware simulado até um kernel com escalonamento preemptivo, memória virtual paginada sob demanda, *swap* em disco e tratamento de falhas de acesso à memória.

---

## Visão Geral das Etapas

| Etapa | Foco | Principais entregas | Relatório / Detalhes |
|---|---|---|---|
| **T1** | Extensão de Hardware (E/S) | Novo dispositivo de números aleatórios na porta `0x0033` do simulador e programa de teste em C | [`T1/`](T1/) |
| **T2** | Processos e Escalonamento Preemptivo | Tabela de processos, *syscalls*, E/S bloqueante, **Round-Robin** e **Prioridade Dinâmica**, coleta de métricas globais e por processo | [Relatório do T2](T2/relatorio/relatorio.md) |
| **T3** | Memória Virtual e Substituição de Páginas | Paginação sob demanda (512 B/página), *swap* de dados/pilha em disco, **FIFO** e **LRU por envelhecimento** | [Relatório do T3](T3/relatorio/relatorio.md) |

---

## O que foi construído

### T1: Dispositivo de Aleatoriedade no Simulador
- Adição de um novo dispositivo mapeado na porta de E/S `0x0033` em [`simulador_completo/src/dispositivos.c`](simulador_completo/src/dispositivos.c) e [`dispositivos.h`](simulador_completo/src/dispositivos.h), fornecendo um byte aleatório (`[0, 255]`) a cada leitura.
- Programa de usuário [`T1/t1-gerador-num-aleatorio.c`](T1/t1-gerador-num-aleatorio.c) lendo diretamente da nova porta via `mancha_in(0x0033)`.

### T2: Kernel Multitarefa, Escalonamento Preemptivo e Métricas
- **Kernel modularizado** ([`T2/kernel.c`](T2/kernel.c), [`T2/ponte.asm`](T2/ponte.asm), [`T2/syscalls.h`](T2/syscalls.h)) com ciclo de vida completo de processos (`PRONTO`, `EXECUTANDO`, `BLOQUEADO`), chamadas de sistema para criação/encerramento de processos e E/S bloqueante no console.
- **Duas políticas de escalonamento preemptivo** com *quantum* configurável em interrupções de relógio:
  - **Round-Robin (RR)**: fila circular FIFO.
  - **Prioridade Dinâmica**: cálculo inteiramente em aritmética inteira (escala de `0` a `1000`, contornando a ausência de ponto flutuante no compilador `mcc`), favorecendo processos interativos que bloqueiam antes de esgotar sua fatia de CPU.
- **Instrumentação e contadores acima de 16 bits**: biblioteca [`T2/tempo.c`](T2/tempo.c) (`struct Tempo` em base 10.000) para medir tempo total, tempo ocioso, preempções, interrupções por vetor, tempo de retorno e tempo médio de resposta, preservando histórico mesmo após o encerramento dos processos.

### T3: Memória Virtual Paginada, *Swap* em Disco e Isolamento de Falhas
- **Gerenciador de quadros físicos** ([`T3/quadros.c`](T3/quadros.c)) sobre os 64 KiB endereçáveis pela BIOS de disco, com mapeamento reverso por quadro (`donos_quadros`) e teto configurável (`LIMITE_QUADROS_USUARIO`) para testes sob pressão de memória.
- **Carga sob demanda e *swap*** ([`T3/memoria_processo.c`](T3/memoria_processo.c), [`T3/disco.c`](T3/disco.c)):
  - Páginas de código (512 B) carregadas do disco apenas na primeira falta de página e marcadas como somente leitura.
  - Páginas modificadas de dados/pilha são gravadas na área de *swap* em disco quando substituídas, e são restauradas automaticamente antes de o processo ganhar CPU de novo.
  - Proteção contra remoção da página de dados do processo em execução e da página do *opcode* em instruções que cruzam fronteira de página, i.e ocupam 2 páginas.
- **Políticas de substituição de páginas**: **FIFO** e **LRU por envelhecimento** (contador de 8 bits atualizado a cada interrupção do relógio a partir do bit de acesso do hardware).
- **Isolamento de falhas de memória**: acessos inválidos em modo usuário (ex.: página de dados não mapeada) encerram apenas o processo faltoso, preservando o restante do sistema.

---

## Destaques dos Resultados Experimentais

Todos os experimentos foram executados de forma determinística e reproduzível com um executor sem interface ([`T2/testes/executa.c`](T2/testes/executa.c)) e scripts automatizados.

### Escalonamento Preemptivo (T2: Carga com bloqueio de E/S)
Comparação do tempo médio de resposta (em instruções do simulador) de um processo interativo competindo com 2 processos limitados por CPU ([relatório completo](T2/relatorio/relatorio.md)):

| Quantum (# de interrupções de relógio) | Round-Robin | Prioridade Dinâmica | Redução no tempo de resposta |
|---:|---:|---:|---:|
| 2 | 65.256 | 25.610 | **-60,75%** |
| 4 | 131.923 | 52.325 | **-60,34%** |
| 8 | 212.183 | 51.811 | **-75,58%** |

### Memória Virtual e Substituição de Páginas (T3)
Resumo dos 3 cenários validados ([relatório completo](T3/relatorio/relatorio.md)):

- **Variação de quadros (processo único, 16 execuções):** sob pressão moderada (4 e 5 quadros), o **LRU por envelhecimento** reduziu as faltas de página em **28,8%** e **37,7%** frente ao FIFO. Sob restrição extrema (3 quadros), o FIFO superou o LRU devido à janela de amostragem do relógio. O menor limite funcional para a carga foi de **2 quadros**.
- **Concorrência e *swap* (5 processos simultâneos, 6 execuções):** todos os processos validaram integridade de pilha e registradores sob preempção e falta de página. Com 16 e 3 quadros, as marcas únicas de cada processo (`0x1234` a `0x5678`) foram verificadas diretamente nos setores de *swap* da imagem de disco.
- **Acesso inválido à memória (*segfault*):** uma leitura fora dos limites em um processo filho encerrou apenas o filho (vetor 5), permitindo que o `init` continuasse normalmente até falhar propositalmente e conduzir o encerramento limpo do SO.

---

## Estrutura do Repositório

```text
.
├── T1/                   # Programa C de teste do dispositivo de aleatoriedade (porta 0x0033)
├── T2/                   # Kernel multitarefa, escalonadores (RR/Prioridade), testes, métricas e relatório
├── T3/                   # Kernel com paginação, swap, FIFO/LRU, 3 casos de teste, métricas e relatório
├── simulador_completo/   # Simulador do processador Mancha, montador e mob2bin (estendido no T1)
├── compilador_c/         # Compilador C (mcc) e runtime para o processador Mancha
├── bios_mancha/          # BIOS e exemplos de referência da arquitetura
├── docs/
│   └── mancha.md         # Documentação de referência da arquitetura Mancha
├── mancha.pdf            # Especificação original do processador Mancha (UFSM)
└── Makefile              # Atalhos de compilação e execução na raiz
```

---

## Como Compilar e Executar

### Pré-requisitos
- `gcc`, `make`, `bash`, `awk`
- Biblioteca `ncurses` (usada pela interface de terminal do simulador)

### Compilação geral
Na raiz do repositório, compile o simulador, o compilador C, a BIOS e os kernels T2 e T3:

```bash
make all
```

### Executar cada etapa

```bash
# T1: compilar e executar o gerador de número aleatório
make executar ARQ=T1/t1-gerador-num-aleatorio.c

# T2: executar o kernel multitarefa no simulador interativo
make executar-t2

# T3: executar o kernel com memória virtual paginada e disco no simulador
make executar-t3
```

### Reproduzir os experimentos e testes automatizados

```bash
# T2: 12 execuções (DEMO_CPU e DEMO_BLOQUEIO x RR e Prioridade x quantums 2, 4 e 8)
make -C T2/testes rodar-todos

# T3 (Experimento 1): comparação FIFO vs. LRU variando o limite de quadros (16 execuções)
make -C T3 comparar

# T3 (Experimento 2): execução concorrente com 5 processos e verificação de swap em disco
bash T3/testes2/testar_t3_multiprocesso.sh

# T3 (Experimento 3): isolamento de acesso inválido à memória (segmentation fault)
bash T3/testes3/testar_segfault.sh
```

---

## Documentação e Créditos

O processador didático **Mancha** foi idealizado por **Marcelo Pasin** (Universidade Federal de Santa Maria, UFSM). As ferramentas base em `simulador_completo/`, `compilador_c/` e `bios_mancha/`, bem como os documentos de referência em [`docs/mancha.md`](docs/mancha.md) e [`mancha.pdf`](mancha.pdf), integram o ambiente fornecido pela disciplina de Sistemas Operacionais, ministrado pelo professor **João Vicente Ferreira Lima**.