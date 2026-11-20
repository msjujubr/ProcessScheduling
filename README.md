# Simulador Multicore RISC 16-bits - Prática 5

Versão inicial modular que amplia o simulador RISC single-core do repositório `OperationalSystem` para estudar execução multicore, escalonamento e memória paginada.

## Requisitos

- Linux ou ambiente compatível com `g++` e Make;
- compilador com suporte a C++17;
- Python 3 para testes e experimentos;
- `matplotlib` para gerar os gráficos (`python3 -m pip install matplotlib`).

## Compilar e executar

```bash
make
./build/simulador
```

Para compilar o artigo em PDF no formato IEEE, com os gráficos da pasta `article/figures`:

```bash
cd article && make
```

Exemplo de execução com quatro núcleos, Round Robin preemptivo, quantum de três instruções, FIFO e RAM de 64 palavras:

```bash
./build/simulador \
  --workload-dir tests \
  --cores 4 \
  --mode preemptive \
  --scheduler rr \
  --quantum 3 \
  --memory-words 64 \
  --page-words 16 \
  --replacement fifo \
  --output-dir results/rr_4cores
```

### Opções

| Opção | Valores | Padrão |
|---|---|---|
| `--cores` | inteiro >= 1 | `4` |
| `--mode` | `preemptive`, `nonpreemptive` | `preemptive` |
| `--scheduler` | `fcfs`, `sjn`, `rr`, `priority` | `rr` |
| `--quantum` | inteiro >= 1, em instruções | `4` |
| `--memory-words` | múltiplo de 16 | `256` |
| `--page-words` | nesta versão, `16` | `16` |
| `--replacement` | `fifo`, `lru` | `lru` |
| `--workload-dir` | diretório com arquivos `.txt` | `tests` |
| `--output-dir` | diretório de resultados | `results` |

## Formato dos programas

Os programas mantêm a codificação hexadecimal de 16 bits usada no projeto-base. Uma instrução por linha; comentários começam com `;` ou `#`. A seção opcional `.data` contém pares `endereço valor`, também em hexadecimal. Os endereços de código e os endereços indicados por LOAD/STORE são relativos à base de usuário `0x0200`, preservando a convenção do projeto-base.

| Opcode | Formato | Operação |
|---|---|---|
| `1` | `1Raa` | `LOAD R, [aa]` |
| `2` | `2ABC` | `ADD RA, RB, RC` |
| `3` | `3Raa` | `STORE R, [aa]` |
| `4` | `4ABC` | `SUB RA, RB, RC` |
| `5` | `5ABC` | `AND RA, RB, RC` |
| `6` | `6ABC` | `OR RA, RB, RC` |
| `7` | `7ABd` | `BEQ RA, RB, deslocamento relativo com sinal de 4 bits |
| `8` | `8xxx` | `JUMP endereço virtual absoluto de 12 bits` |
| `F` | `F000` | `HALT` |

Exemplo: `100A` carrega em `R0` o conteúdo do endereço virtual `0x000A`; `2201` calcula `R2 = R0 + R1`.

Cada processo possui contexto independente (registradores, PC e IR) e espaço de endereçamento virtual próprio. A RAM física, no entanto, é compartilhada. O endereço virtual é de 16 bits, dividido em 12 bits de número de página e 4 bits de deslocamento: página de 16 palavras. A tabela de páginas mapeia as páginas residentes em quadros físicos. Em falta de página, FIFO ou LRU seleciona um quadro global; a página removida é preservada no backing store simulado do processo.

## Escalonamento e modos

- **FCFS:** ordem de chegada; no modo preemptivo, a fila usa quantum e reencaminha o processo ao final da fila.
- **SJN:** menor estimativa de instruções restantes; no modo preemptivo, a seleção periódica equivale a SRTF aproximado pela estimativa inicial de tamanho do programa.
- **RR:** fila circular; no modo não preemptivo, sem quantum, comporta-se como FCFS.
- **Prioridade:** maior valor numérico primeiro; empates seguem a ordem de chegada. No modo preemptivo, a prioridade é reavaliada ao fim de cada quantum.

Todos os programas são lidos antes de iniciar a simulação. Não existe mecanismo de admissão de novos processos durante a execução do lote.

## Saídas

Cada execução cria no diretório indicado:

- `metrics.csv`: métricas globais;
- `process_metrics.csv`: ciclos, retorno, espera, trocas de contexto, faltas, referências à memória e estado final dos registradores por processo;
- `core_metrics.csv`: ciclos ocupados, despachos e eficiência por núcleo;
- `events.log`: eventos de despacho, preempção e finalização.

Convenções: o tempo de CPU de um processo corresponde ao número de instruções executadas; o turnaround é o instante global de conclusão, pois todos os processos chegam em `t=0`; a espera é `turnaround - CPU`. O contexto de usuário inicia em `PC=0x0200`; os offsets de LOAD/STORE são somados à base `0x0200`. Uma instrução consome um ciclo do núcleo. A falta de página é contabilizada, mas não adiciona latência de E/S nesta primeira versão. Trocas de contexto também são contabilizadas sem custo de ciclo.

## Testes e experimentos

```bash
make test
make benchmark
```

`make benchmark` compara 1, 2 e 4 núcleos para os quatro escalonadores e os dois modos, além de FIFO/LRU. O caso de 1 núcleo é a referência single-core experimental da implementação atual. Os CSVs e gráficos são salvos em `experiments/`, e as figuras usadas pelo artigo são atualizadas em `article/figures/`. Para incorporar os gráficos atualizados ao PDF, execute `cd article && make`.

## Observação importante sobre o baseline

O repositório original foi consultado pela documentação pública disponível, mas não foi possível clonar os arquivos-fonte nesta sessão. Assim, esta versão preserva a ISA descrita no README e no exemplo do projeto-base e implementa o baseline experimental como a configuração `--cores 1`. Antes da entrega, recomenda-se validar a equivalência de instruções contra a versão original local e, caso a equipe disponha do código-fonte do commit-base, integrar diretamente a unidade de execução original.
