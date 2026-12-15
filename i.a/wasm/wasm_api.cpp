// Ponte entre o JavaScript e o núcleo. Não há regra de xadrez aqui: as funções
// só repassam os pedidos para um objeto Game.
#include "Chess.h"

namespace {
// A página tem uma partida só. response guarda o último JSON, porque o ponteiro
// devolvido por c_str() só vale enquanto a string existir (até a próxima chamada).
chess::Game game;
std::string response;
}

// extern "C" mantém os nomes das funções sem as mudanças que o C++ faz neles,
// para o JavaScript conseguir encontrá-las.
extern "C" {
const char* chess_state() { response = game.json(); return response.c_str(); }
void chess_reset() { game.reset(); }
int chess_move(int from, int to, int promotion) {
    // Confiro o número antes de converter para char, para um valor grande não ser
    // cortado e virar uma letra válida por acidente. from e to inválidos são recusados
    // por play, que só aceita lances da lista legal.
    if (promotion != 0 && promotion != 'q' && promotion != 'r' && promotion != 'b' && promotion != 'n') return 0;
    return game.play({from,to,static_cast<char>(promotion)}) ? 1 : 0;
}
}
