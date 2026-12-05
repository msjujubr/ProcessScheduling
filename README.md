# Simulador Multicore RISC 16-bits 

![C++](https://img.shields.io/badge/C++17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)
![Python](https://img.shields.io/badge/Python-3776AB?style=for-the-badge&logo=python&logoColor=white)
![Matplotlib](https://img.shields.io/badge/Matplotlib-11557C?style=for-the-badge&logo=plotly&logoColor=white) ![Sistemas Operacionais](https://img.shields.io/badge/Sistemas%20Operacionais-Gerenciamento%20de%20Processos-2E8B57?style=for-the-badge)
![Arquitetura](https://img.shields.io/badge/Arquitetura-Multicore-6A5ACD?style=for-the-badge)
![Escalonamento](https://img.shields.io/badge/Escalonamento-FCFS%20%7C%20SJN%20%7C%20RR%20%7C%20Priority-FF8C00?style=for-the-badge)
![Memória](https://img.shields.io/badge/Gerenciamento%20de%20Mem%C3%B3ria-Virtual%20%7C%20Paginação-4479A1?style=for-the-badge)
![Substituição de Páginas](https://img.shields.io/badge/Page%20Replacement-FIFO%20%7C%20LRU-8A2BE2?style=for-the-badge)
![GNU Make](https://img.shields.io/badge/GNU%20Make-Build%20System-427819?style=for-the-badge&logo=gnu&logoColor=white)
![Linux](https://img.shields.io/badge/Linux-Ubuntu-FCC624?style=for-the-badge&logo=linux&logoColor=black)

Extensão multicore do simulador RISC de 16 bits do repositório [OperationalSystem](https://github.com/msjujubr/OperationalSystem). Esta versão mantém a ISA e reutiliza a implementação modular da CPU (banco de registradores, ULA e unidade de controle), acrescentando escalonamento de processos, troca de contexto e memória virtual paginada com RAM física compartilhada.


## Requisitos e ambiente

- Linux ou ambiente compatível;
- `g++` com suporte a C++17;
- GNU Make;
- Python 3 para testes e experimentos;
- `matplotlib` para os gráficos (`python3 -m pip install matplotlib`).

## Compilar e executar

```bash
make
make test
```

Execução com quatro núcleos, Round Robin preemptivo, quantum de quatro ciclos, RAM de 64 palavras e substituição LRU:

```bash
./build/simulador \
  --workload-dir tests \
  --cores 4 \
  --mode preemptive \
  --scheduler rr \
  --quantum 4 \
  --memory-words 64 \
  --page-words 16 \
  --replacement lru \
  --output-dir results/rr_4cores
```

### Opções de execução

| Opção | Valores | Padrão |
|---|---|---|
| `--workload-dir` | diretório de arquivos `.txt` | `tests` |
| `--cores` | inteiro ≥ 1 | `4` |
| `--mode` | `preemptive`, `nonpreemptive` | `preemptive` |
| `--scheduler` | `fcfs`, `sjn`, `rr`, `priority` | `rr` |
| `--quantum` | inteiro ≥ 1, ciclos de CPU | `4` |
| `--memory-words` | múltiplo de 16, palavras físicas | `256` |
| `--page-words` | nesta versão, `16` | `16` |
| `--replacement` | `fifo`, `lru` | `lru` |
| `--output-dir` | diretório de resultados | `results

## Memória virtual e substituição

A arquitetura mantém palavras de 16 bits e endereços virtuais de 16 bits. O endereço é dividido em:

- **12 bits** para o número do bloco/página virtual;
- **4 bits** para o deslocamento, totalizando 16 palavras por página.

Cada processo possui uma tabela de páginas e um backing store simulado próprio. A RAM física é única e compartilhada pelos núcleos. Em uma falta de página, o gerenciador procura um quadro livre; se não houver, aplica FIFO ou LRU globalmente. Páginas removidas são preservadas no backing store do processo proprietário.

A área virtual abaixo de `0x0200` é protegida, preservando a reserva do sistema operacional do projeto-base. O tamanho do bloco permanece em 16 palavras para manter a divisão 12+4 da arquitetura original.

## Escalonamento e preempção

São implementadas quatro políticas:

- **FCFS:** seleciona o processo pronto mais antigo;
- **SJN:** seleciona a menor estimativa de serviço restante; a estimativa inicial é calculada a partir das instruções do arquivo, considerando custo adicional de `LOAD` e `STORE`;
- **RR:** utiliza fila circular e quantum;
- **Prioridade:** maior valor numérico representa maior prioridade; empates respeitam a ordem de chegada.

No modo não preemptivo, o processo permanece no núcleo até executar `HALT`. No modo preemptivo, o processo é interrompido ao atingir o quantum, salvo seu `CPUContext` no PCB e retorna ao fim da fila de prontos. O SJN preemptivo reavalia os tempos de serviço estimados a cada nova seleção de processo, aproximando SRTF em fatias de quantum. O contexto restaurado inclui `R0`–`R7`, `PC` e `IR`. A troca ocorre apenas entre instruções completas: um `LOAD` ou `STORE` não é interrompido entre seu acesso de busca e seu acesso de dados.

## Modelo temporal e métricas

O modelo temporal acompanha o `OperationalSystem`: cada busca de instrução consome um ciclo de acesso à RAM; `LOAD` e `STORE` consomem mais um ciclo de acesso a dados. Portanto, uma instrução aritmética/lógica ou de desvio custa um ciclo, enquanto `LOAD`/`STORE` custam dois. Faltas de página são contabilizadas, mas não recebem penalidade adicional de disco nesta versão. Trocas de contexto também não adicionam ciclos.

Como todos os processos chegam em `t=0`:

- **tempo de retorno (turnaround):** instante global de conclusão do processo;
- **tempo de espera:** turnaround menos os ciclos de CPU do processo;
- **utilização global:** ciclos ocupados somados divididos por `número de núcleos × tempo global`;
- **eficiência por núcleo:** ciclos ocupados do núcleo divididos pelo tempo global;
- **throughput:** processos concluídos por ciclo global.

Cada execução gera `metrics.csv`, `process_metrics.csv`, `core_metrics.csv` e `events.log`.

## Testes e experimentos

```bash
make test
make benchmark
```

Os testes de regressão incluem programas do diretório `OperationalSystem/tests`, cobrindo soma, operações aritméticas/lógicas e laço com `BEQ`/`JUMP`, além dos casos de desvio tomado e não tomado. A matriz de experimentos compara 1, 2 e 4 núcleos, os quatro escalonadores, os dois modos de execução e as políticas FIFO/LRU. Os CSVs e gráficos são salvos em `experiments/`.

A configuração com um núcleo fornece a referência single-core experimental do simulador revisado. Para comparação rigorosa com resultados anteriores do `OperationalSystem`, deve-se utilizar o mesmo lote, a mesma convenção de ciclos e explicitar que o projeto-base executava jobs sequencialmente. Este pacote entrega o simulador e os dados/gráficos; o artigo científico no template IEEE continua sendo um artefato separado da implementação.

<!-- ## Estrutura do Projeto -->
<!-- 
```text
.
├── include/              # PCB, modelos, loader, memória e escalonador
├── src/
│   ├── cpu/              # CPU modular portada do OperationalSystem
│   │   ├── control/      # Unidade de controle
│   │   ├── registers/    # Banco de registradores e CPUContext
│   │   └── ula/          # Unidade lógica e aritmética
│   ├── memory_manager.cpp
│   ├── program_loader.cpp
│   ├── scheduler.cpp
│   └── simulator.cpp
├── scripts/              # Testes e matriz experimental
├── tests/                # Lote compatível com OperationalSystem
└── tests_isa/            # Testes dirigidos de BEQ/JUMP
``` -->
