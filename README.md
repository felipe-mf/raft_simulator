# Raft Simulator

Simulador do algoritmo de consenso Raft - Felipe M. Fagundes, 196861

Laboratório de Programação III

## O que é

O Raft é o algoritmo que faz um grupo de servidores concordar sobre uma mesma sequência de
comandos, mesmo com servidores caindo e mensagens se perdendo. O simulador roda um cluster
de até 9 servidores e desenha na tela o que acontece entre eles: quem é líder, quais mensagens
estão em trânsito e como está o log de cada um.

## Como funciona

A simulação usa tempo discreto. Cada passo avança o relógio simulado em milissegundos, entrega
as mensagens que chegaram e dispara os timeouts que venceram. Com isso dá para pausar e
avançar passo a passo, e a mesma semente gera sempre a mesma execução.

- **Eleição:** todo servidor começa como follower. Se fica sem ouvir o líder até o timeout
  (sorteado entre o mínimo e o máximo configurados), vira candidato, incrementa o termo e pede
  votos. Quem recebe a maioria vira líder.
- **Replicação:** o líder recebe os comandos do cliente, adiciona ao próprio log e envia aos
  outros por `AppendEntries`. Quando a maioria confirma, a entrada é considerada commitada.
  Sem comandos novos, o líder manda heartbeats para continuar no cargo.
- **Falhas:** um servidor pode ser derrubado e reiniciado, separado em partições de rede, e
  a rede pode perder uma porcentagem das mensagens.
- **Persistência:** `currentTerm`, `votedFor` e o log de cada servidor são gravados em JSON
  (`node_<id>.json`). Ao reiniciar, o servidor lê o arquivo e volta com esse estado. No Linux
  os arquivos ficam em `~/.local/share/raft_simulator/nodes/`.

O código fica dividido em duas partes: `src/core` e `src/persistence` formam a biblioteca
`raftcore`, que tem o algoritmo e não depende de interface gráfica, e `src/gui` só desenha o
estado e repassa as ações do usuário.

## Como usar

- **Executar / Pausar** (`Espaço`) e **Passo +10 ms** (`→`) controlam o tempo. A
  **Velocidade** muda o ritmo da animação.
- **Enviar ao líder** manda um comando do cliente. Se o campo estiver vazio, é gerado um
  comando `x=1`, `x=2`, e assim por diante.
- Clique com o botão direito em um servidor para derrubá-lo, reiniciá-lo ou movê-lo para
  outra partição. Clicando no fundo, a opção é curar todas as partições.
- Em **Configuração** ficam o número de servidores, os timeouts, a latência, a perda de
  mensagens e a semente. **Aplicar e reiniciar** recomeça a simulação com esses valores.
- As abas **Eventos** e **Logs** mostram o que aconteceu e o log de cada servidor.

Exemplo: espere um líder ser eleito, pause, mova o líder para a Partição A, envie um comando e
volte a executar. O comando fica parado no líder isolado, que não consegue maioria, enquanto o
resto do cluster elege outro líder. Ao curar a partição, o líder antigo vê o termo maior,
volta a ser follower e descarta a entrada que não foi commitada.

## Como rodar

Requisitos: Qt 6 com o módulo Widgets (usei o 6.12), CMake 3.16 ou mais novo e um compilador
com C++20.

Pelo Qt Creator: abra o `CMakeLists.txt`, escolha um kit Qt 6 e rode com `Ctrl+R`.

Pelo terminal:

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=<caminho-do-qt>/6.12.0/gcc_64
cmake --build build
./build/raft_simulator
```

## Referência

Diego Ongaro e John Ousterhout. *In Search of an Understandable Consensus Algorithm (Extended
Version)*, 2014. <https://raft.github.io/raft.pdf>
