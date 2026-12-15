# ChessGame

Um jogo de xadrez para duas pessoas no mesmo dispositivo. O projeto usa C++ para as regras e WebAssembly para executá-las no navegador. A interface é feita com HTML, CSS e JavaScript, sem frameworks.

**Jogue no navegador:** [ChessGame](https://LucasBritoSilva.github.io/Chess/)

## Propósito e uso de IA

Este projeto nasceu da vontade de explorar o desenvolvimento de jogos em C++, usando o xadrez para estudar e experimentar a linguagem na prática. O foco de aprendizado foi a construção do núcleo do jogo em C++ e a compreensão do funcionamento de suas regras.

As demais partes do projeto, incluindo a interface web, a integração com WebAssembly, a configuração de publicação e os materiais de apoio, foram desenvolvidas com auxílio de inteligência artificial para viabilizar e complementar essa experiência de aprendizado.

## Organização do repositório

```text
brito/           Núcleo do jogo e regras do xadrez, em C++
  include/       Declarações (Chess.h)
  src/           Tabuleiro (Board.cpp) e partida (Game.cpp)
i.a/             Interface e material de apoio
  web/           Página publicada: HTML, CSS, JavaScript e imagens
  wasm/          Ponte em C++ entre o JavaScript e o núcleo
  scripts/       Compilação, servidor local e execução dos testes
  tests/         Testes do núcleo, da integração e da interface
.github/         Publicação no GitHub Pages
```

Essa divisão mostra o foco de aprendizado do projeto. Ela organiza os assuntos, e não serve como prova de autoria de cada arquivo.

## Limitações

- Os empates implementados são afogamento e material insuficiente básico. Não há regra dos 50 ou 75 lances, repetição de posição, reivindicação ou botão de acordo.
- Material insuficiente cobre reis isolados; rei e um bispo ou cavalo contra rei; e posições só com reis e bispos, todos os bispos em casas da mesma cor. Posições mortas mais complexas não são detectadas automaticamente.
- A partida fica na memória da aba. Recarregar ou fechar a página perde o progresso. Não há opção de desfazer.
- O jogo é local: não tem adversário controlado pelo computador nem partidas online.
- A interface foi conferida no Chrome, em tamanhos de computador, tablet e celular simulados. Não houve teste em aparelhos físicos, Firefox ou Safari.
