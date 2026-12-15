// Este cabeçalho é o "índice" do núcleo: mostra o que existe (tipos, classes e funções).
// O como cada coisa funciona fica nos arquivos .cpp. Assim, quem usa o jogo só precisa
// incluir este arquivo, sem ver os detalhes.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace chess {

// Com enum class eu escrevo Color::White e o compilador não deixa misturar cor com número.
enum class Color { White, Black };
Color opposite(Color color);
bool isWhite(char piece);
// Diz se a peça é daquela cor. Casa vazia ('.') não é de ninguém.
bool belongsTo(char piece, Color color);
// Convertem entre o índice usado no código (0 a 63) e o nome da casa ("a1" a "h8").
// Se a casa não existir, squareName devolve "-" e squareIndex devolve -1.
std::string squareName(int square);
int squareIndex(const std::string& name);

// Um lance é só "de onde" e "para onde". Uso struct porque são dados simples e públicos.
struct Move {
    // -1 não é casa nenhuma: é o valor de um lance ainda não preenchido.
    int from = -1;
    int to = -1;
    // Peça escolhida na promoção: 'q' dama, 'r' torre, 'b' bispo ou 'n' cavalo.
    // Fica 0 nos lances comuns.
    char promotion = 0;
    // Permite comparar lances com ==. A promoção entra na conta: promover para dama
    // e para cavalo são lances diferentes, mesmo saindo e chegando nas mesmas casas.
    // O const no final avisa que o método não altera o objeto.
    bool operator==(const Move& other) const;
    // Texto curto do lance, como "e2e4" ou "a7a8q".
    std::string uci() const;
};

// Board é uma posição do jogo: onde estão as peças e tudo que as regras precisam saber
// além disso (de quem é a vez, roques possíveis, en passant).
//
// O tabuleiro é um vetor de 64 caracteres: a1 = 0, b1 = 1, ..., h8 = 63.
// Então índice = linha * 8 + coluna. Maiúsculas são brancas (P N B R Q K),
// minúsculas são pretas e '.' é casa vazia.
class Board {
public:
    std::array<char, 64> squares{};
    Color turn = Color::White;
    // Direitos de roque guardados em bits: 1 = brancas curto, 2 = brancas longo,
    // 4 = pretas curto, 8 = pretas longo. 15 significa que os quatro ainda valem.
    int castling = 15;
    // Casa que um peão acabou de "pular" ao andar duas. É nela que o en passant termina.
    // -1 quando o último lance não foi um avanço duplo.
    int enPassant = -1;
    // Meios-lances desde a última captura ou movimento de peão. É contado e vai para o FEN,
    // mas o jogo não aplica a regra dos 50 lances.
    int halfmove = 0;
    // Número da jogada: aumenta depois que as pretas jogam.
    int fullmove = 1;

    Board();
    // FEN é um texto que descreve uma posição. static porque fromFen cria um Board novo,
    // então não precisa de um que já exista.
    static Board fromFen(const std::string& fen);
    std::string fen() const;
    // A casa está sendo atacada por alguma peça da cor "by"?
    bool attacked(int square, Color by) const;
    int king(Color color) const;
    bool inCheck(Color color) const;
    // Todos os lances permitidos para quem está na vez.
    std::vector<Move> legalMoves() const;
    // Devolve uma cópia da posição já com o lance feito, sem mexer nesta. Serve para simular.
    // Ela não confere se o lance é permitido: isso é responsabilidade de quem chama.
    Board after(const Move& move) const;
    bool insufficientMaterial() const;
private:
    // Lances que respeitam o movimento de cada peça, mas que ainda podem deixar o próprio
    // rei em xeque. Fica em private porque fora da classe só interessam os lances legais.
    std::vector<Move> pseudoMoves() const;
};

// Um lance que já aconteceu, do jeito que aparece no histórico.
// san é a notação curta, como "Nf3" ou "O-O".
struct PlayedMove {
    Move move;
    std::string san;
    Color player = Color::White;
    int number = 1;
};

// Game controla a partida: a posição atual, o histórico e o resultado.
// A diferença para Board é que aqui o lance é conferido antes e muda o jogo de verdade.
class Game {
public:
    Game();
    // Começa de uma posição qualquer (útil nos testes). explicit impede que um Board
    // vire um Game sem eu pedir.
    explicit Game(const Board& position);
    void reset();
    // Estes métodos devolvem referências const: quem chama consegue ler sem copiar,
    // mas não consegue alterar o estado por fora.
    const Board& board() const { return board_; }
    const std::vector<PlayedMove>& history() const { return history_; }
    // "playing", "checkmate", "stalemate" (afogamento) ou "insufficient" (falta de material).
    const std::string& status() const { return status_; }
    bool finished() const { return status_ != "playing"; }
    // Tenta fazer o lance. Devolve false, sem mudar nada, se ele não for permitido.
    bool play(const Move& move);
    // Estado da partida em JSON, que é o formato que a interface lê.
    std::string json() const;
private:
    // O _ no final do nome me ajuda a reconhecer os atributos privados.
    Board board_;
    std::vector<PlayedMove> history_;
    std::string status_ = "playing";
    void evaluate();
    std::string notation(const Move& move, const std::vector<Move>& legal) const;
};

// Conta quantas sequências de lances existem até certa profundidade. Os testes comparam
// esse número com valores conhecidos para achar erros na geração de movimentos.
std::uint64_t perft(const Board& board, int depth);

} // namespace chess
