#include "Chess.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <stdexcept>

namespace chess {
// Namespace sem nome: o que está aqui dentro só é visto por este arquivo.
namespace {
// Tipo da peça sem a cor: 'N' e 'n' viram 'n'. O cast para unsigned char é uma
// exigência de std::tolower para não dar comportamento indefinido.
char type(char p) { return static_cast<char>(std::tolower(static_cast<unsigned char>(p))); }
// Confiro coluna e linha separadas. Só olhar o índice 0..63 deixaria uma peça
// "dar a volta" de uma borda do tabuleiro para a outra.
bool inside(int f, int r) { return f >= 0 && f < 8 && r >= 0 && r < 8; }
// Deslocamentos {coluna, linha}. constexpr: tabelas fixas, definidas na compilação.
// Em directions, as 4 primeiras são retas e as 4 últimas são diagonais,
// e o código usa essa ordem para separar torre de bispo.
constexpr int knightSteps[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
constexpr int directions[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
}

Color opposite(Color c) { return c == Color::White ? Color::Black : Color::White; }
bool isWhite(char p) { return p >= 'A' && p <= 'Z'; }
bool belongsTo(char p, Color c) { return p != '.' && isWhite(p) == (c == Color::White); }
std::string squareName(int s) {
    if (s < 0 || s >= 64) return "-";
    return std::string{static_cast<char>('a' + s % 8), static_cast<char>('1' + s / 8)};
}
int squareIndex(const std::string& name) {
    if (name.size() != 2 || name[0] < 'a' || name[0] > 'h' || name[1] < '1' || name[1] > '8') return -1;
    return (name[1] - '1') * 8 + name[0] - 'a';
}
bool Move::operator==(const Move& m) const { return from == m.from && to == m.to && promotion == m.promotion; }
std::string Move::uci() const { return squareName(from) + squareName(to) + (promotion ? std::string(1, promotion) : ""); }

// A posição inicial começa por a1, por isso as brancas (maiúsculas) vêm primeiro.
Board::Board() {
    const std::string initial = "RNBQKBNRPPPPPPPP................................pppppppprnbqkbnr";
    std::copy(initial.begin(), initial.end(), squares.begin());
}

// Lê os seis campos do FEN e recusa posições incoerentes lançando std::invalid_argument.
Board Board::fromFen(const std::string& fen) {
    Board b;
    b.squares.fill('.');
    std::istringstream input(fen);
    std::string placement, side, rights, ep, extra;
    if (!(input >> placement >> side >> rights >> ep >> b.halfmove >> b.fullmove) || (input >> extra))
        throw std::invalid_argument("FEN: expected six fields");
    // O FEN descreve o tabuleiro da linha 8 para a 1, da coluna a para a h.
    // Número quer dizer casas vazias seguidas e '/' troca de linha.
    int rank = 7, file = 0;
    for (char p : placement) {
        if (p == '/') {
            if (file != 8 || rank == 0) throw std::invalid_argument("FEN: invalid rank");
            --rank; file = 0;
        } else if (p >= '1' && p <= '8') {
            file += p - '0';
        } else {
            if (std::string("PNBRQKpnbrqk").find(p) == std::string::npos || file >= 8)
                throw std::invalid_argument("FEN: invalid piece");
            if (type(p) == 'p' && (rank == 0 || rank == 7)) throw std::invalid_argument("FEN: pawn on last rank");
            b.squares[rank * 8 + file++] = p;
        }
        if (file > 8) throw std::invalid_argument("FEN: rank overflow");
    }
    if (rank != 0 || file != 8 || (side != "w" && side != "b") || b.halfmove < 0 || b.fullmove < 1)
        throw std::invalid_argument("FEN: invalid position");
    b.turn = side == "w" ? Color::White : Color::Black;
    b.castling = 0;
    if (rights != "-") for (char c : rights) {
        auto bit = std::string("KQkq").find(c);
        if (bit == std::string::npos || (b.castling & (1 << bit))) throw std::invalid_argument("FEN: castling rights");
        b.castling |= 1 << bit;
    }
    // Cada lado precisa de exatamente um rei, senão as regras de xeque não fazem sentido.
    if (std::count(b.squares.begin(), b.squares.end(), 'K') != 1 ||
        std::count(b.squares.begin(), b.squares.end(), 'k') != 1)
        throw std::invalid_argument("FEN: expected two kings");
    // Só aceito direito de roque se o rei e a torre estiverem nas casas de origem.
    for (int i = 0; i < 4; ++i) {
        const int rookSquares[] = {7,0,63,56};
        if ((b.castling & (1 << i)) &&
            (b.squares[i < 2 ? 4 : 60] != (i < 2 ? 'K' : 'k') || b.squares[rookSquares[i]] != (i < 2 ? 'R' : 'r')))
            throw std::invalid_argument("FEN: missing castling piece");
    }
    // A casa de en passant precisa combinar com um peão adversário que acabou de andar duas.
    b.enPassant = ep == "-" ? -1 : squareIndex(ep);
    if (ep != "-") {
        const int step = b.turn == Color::White ? 8 : -8;
        if (b.enPassant < 0 || b.enPassant / 8 != (b.turn == Color::White ? 5 : 2) ||
            b.squares[b.enPassant] != '.' || b.squares[b.enPassant - step] != (b.turn == Color::White ? 'p' : 'P') ||
            b.squares[b.enPassant + step] != '.' || b.halfmove != 0)
            throw std::invalid_argument("FEN: invalid en passant");
    }
    // Quem acabou de jogar não pode ter ficado em xeque. Deixo por último porque
    // só dá para testar xeque com o tabuleiro e a vez já preenchidos.
    if (b.inCheck(opposite(b.turn))) throw std::invalid_argument("FEN: previous mover is in check");
    return b;
}

// Caminho inverso de fromFen: monta o texto a partir da posição.
std::string Board::fen() const {
    std::ostringstream out;
    for (int r = 7; r >= 0; --r) {
        int empty = 0;
        for (int f = 0; f < 8; ++f) {
            char p = squares[r * 8 + f];
            if (p == '.') ++empty;
            else { if (empty) out << empty; empty = 0; out << p; }
        }
        if (empty) out << empty;
        if (r) out << '/';
    }
    out << (turn == Color::White ? " w " : " b ");
    if (!castling) out << '-';
    for (int i = 0; i < 4; ++i) if (castling & (1 << i)) out << "KQkq"[i];
    out << ' ' << squareName(enPassant) << ' ' << halfmove << ' ' << fullmove;
    return out.str();
}

// std::find devolve um iterador; subtraindo o começo do vetor eu tenho o índice.
int Board::king(Color c) const {
    const auto it = std::find(squares.begin(), squares.end(), c == Color::White ? 'K' : 'k');
    return it == squares.end() ? -1 : static_cast<int>(it - squares.begin());
}
// Em vez de gerar os lances do adversário, parto da casa e procuro quem a alcança.
bool Board::attacked(int square, Color by) const {
    if (square < 0 || square >= 64) return false;
    const int f = square % 8, r = square / 8;
    // Peão ataca para frente na diagonal. Então um peão branco atacante está uma linha
    // abaixo da casa, e um preto, uma linha acima.
    const int pawnRank = r + (by == Color::White ? -1 : 1);
    for (int df : {-1,1}) if (inside(f + df, pawnRank) && squares[pawnRank * 8 + f + df] == (by == Color::White ? 'P' : 'p')) return true;
    // O cavalo pula, então basta olhar as 8 casas de onde ele poderia vir.
    // auto& pega cada par da tabela por referência, sem copiar.
    for (auto& d : knightSteps) if (inside(f+d[0],r+d[1]) && squares[(r+d[1])*8+f+d[0]] == (by == Color::White ? 'N' : 'n')) return true;
    for (int i = 0; i < 8; ++i) {
        const auto& d = directions[i];
        for (int distance = 1; ; ++distance) {
            int nf = f + d[0]*distance, nr = r + d[1]*distance;
            if (!inside(nf,nr)) break;
            const char p = squares[nr*8+nf];
            // Ando na direção até achar a primeira peça. Ela bloqueia tudo que vem depois,
            // atacando a casa ou não (por isso o break logo abaixo).
            if (p == '.') continue;
            if (belongsTo(p, by) && (type(p) == 'q' || (i < 4 ? type(p) == 'r' : type(p) == 'b') || (distance == 1 && type(p) == 'k'))) return true;
            break;
        }
    }
    return false;
}
// Estar em xeque é ter a casa do rei atacada pelo outro lado.
bool Board::inCheck(Color c) const { return attacked(king(c), opposite(c)); }

// Primeira etapa da geração: como cada peça anda. A segurança do rei é vista depois,
// em legalMoves (o roque é a exceção, conferida aqui mesmo).
std::vector<Move> Board::pseudoMoves() const {
    std::vector<Move> moves;
    // Lambda: uma função local. O [&] deixa ela usar moves e squares por referência.
    // Peão que chega na última linha vira quatro lances, um para cada promoção.
    auto add = [&](int from, int to) {
        if (type(squares[from]) == 'p' && (to/8 == 0 || to/8 == 7)) {
            for (char p : std::string("qrbn")) moves.push_back({from,to,p});
        } else moves.push_back({from,to,0});
    };
    for (int from = 0; from < 64; ++from) {
        char p = squares[from];
        if (!belongsTo(p,turn)) continue;
        const int f = from % 8, r = from / 8;
        // Tenta uma casa de destino. Não entra em casa com peça minha nem captura o rei.
        // O retorno diz se a peça pode continuar andando: só quando a casa estava vazia.
        auto target = [&](int nf, int nr) {
            if (!inside(nf,nr)) return false;
            char dest = squares[nr*8+nf];
            if (belongsTo(dest,turn) || type(dest) == 'k') return false;
            add(from,nr*8+nf);
            return dest == '.';
        };
        // O peão é diferente: anda para um lado só, anda e captura de jeitos diferentes.
        if (type(p) == 'p') {
            const int step = turn == Color::White ? 1 : -1;
            if (inside(f,r+step) && squares[(r+step)*8+f] == '.') {
                add(from,(r+step)*8+f);
                // Avanço duplo: só na linha inicial e só se as duas casas estiverem livres.
                // Fica dentro do if anterior porque o peão não pode pular a primeira casa.
                if (r == (turn == Color::White ? 1 : 6) && squares[(r+2*step)*8+f] == '.') add(from,(r+2*step)*8+f);
            }
            // Na diagonal, o peão só anda se capturar. No en passant o destino está vazio
            // e o peão capturado está ao lado, na casa to - step * 8.
            for (int df : {-1,1}) if (inside(f+df,r+step)) {
                int to = (r+step)*8+f+df;
                if ((belongsTo(squares[to],opposite(turn)) && type(squares[to]) != 'k') ||
                    (to == enPassant && squares[to] == '.' && squares[to-step*8] == (turn == Color::White ? 'p' : 'P'))) add(from,to);
            }
        } else if (type(p) == 'n') {
            for (auto& d : knightSteps) target(f+d[0],r+d[1]);
        } else {
            for (int i = 0; i < 8; ++i) {
                // Bispo pula as direções retas, torre pula as diagonais, dama e rei usam as oito.
                // O rei anda 1 casa; os outros seguem até target devolver false.
                if ((type(p) == 'b' && i < 4) || (type(p) == 'r' && i >= 4)) continue;
                const auto& d = directions[i];
                for (int n = 1; n <= (type(p) == 'k' ? 1 : 7); ++n) if (!target(f+d[0]*n,r+d[1]*n)) break;
            }
            if (type(p) == 'k') {
                const int base = turn == Color::White ? 0 : 56;
                const int rights = turn == Color::White ? 1 : 4;
                const char rook = turn == Color::White ? 'R' : 'r';
                // Roque. base é a primeira casa da linha do rei (a1 = 0 ou a8 = 56), então base + 4
                // é a casa e. Não pode rocar fora dela nem estando em xeque.
                if (from != base+4 || inCheck(turn)) continue;
                for (bool kingside : {true,false}) {
                    // through é a casa que o rei atravessa e to é onde ele termina.
                    const int rookSquare = base + (kingside ? 7 : 0);
                    const int through = base + (kingside ? 5 : 3), to = base + (kingside ? 6 : 2);
                    // Precisa ter o direito, a torre no lugar e o caminho vazio. No roque longo
                    // a casa b também precisa estar vazia, porque a torre passa por ela.
                    if (!(castling & (kingside ? rights : rights*2)) || squares[rookSquare] != rook ||
                        squares[through] != '.' || squares[to] != '.' || (!kingside && squares[base+1] != '.')) continue;
                    // O rei não pode passar nem parar em casa atacada. Simulo com after, que tira o rei
                    // da casa original, para ele não "esconder" o ataque de uma peça que estava atrás.
                    if (!after({from,through,0}).inCheck(turn) && !after({from,to,0}).inCheck(turn)) add(from,to);
                }
            }
        }
    }
    return moves;
}

// Aplica o lance numa cópia. Como o método é const, a posição original não muda:
// é isso que separa simular (after) de jogar de verdade (Game::play).
Board Board::after(const Move& m) const {
    Board next = *this;
    const char p = squares[m.from];
    bool capture = squares[m.to] != '.';
    // En passant: a peça capturada não está na casa de destino, então apago separado.
    if (type(p) == 'p' && m.to == enPassant && squares[m.to] == '.' && m.from%8 != m.to%8) {
        next.squares[m.to + (turn == Color::White ? -8 : 8)] = '.';
        capture = true;
    }
    // Na promoção, coloco a peça escolhida na cor de quem jogou. Se não, a própria peça.
    next.squares[m.to] = m.promotion ? (turn == Color::White ? static_cast<char>(std::toupper(m.promotion)) : m.promotion) : p;
    next.squares[m.from] = '.';
    if (type(p) == 'k') {
        // Mexeu o rei, perdeu os dois roques. ~3 e ~12 apagam só os bits daquela cor.
        next.castling &= turn == Color::White ? ~3 : ~12;
        // Rei andando duas casas só acontece no roque, então a torre também precisa mudar.
        if (std::abs(m.to-m.from) == 2) {
            const int rookFrom = m.to > m.from ? m.from+3 : m.from-4;
            const int rookTo = m.to > m.from ? m.from+1 : m.from-1;
            next.squares[rookTo] = next.squares[rookFrom]; next.squares[rookFrom] = '.';
        }
    }
    // Saiu ou chegou num canto: a torre se moveu ou foi capturada, e aquele roque acaba.
    // A ordem dos cantos (h1, a1, h8, a8) segue a ordem dos bits.
    const int corners[] = {7,0,63,56};
    for (int i = 0; i < 4; ++i) if (m.from == corners[i] || m.to == corners[i]) next.castling &= ~(1 << i);
    // 16 casas de diferença são duas linhas. A casa do meio fica liberada para en passant,
    // mas só no próximo lance, porque este valor é recalculado a cada vez.
    next.enPassant = type(p) == 'p' && std::abs(m.to-m.from) == 16 ? (m.from+m.to)/2 : -1;
    next.halfmove = type(p) == 'p' || capture ? 0 : halfmove+1;
    next.fullmove += turn == Color::Black ? 1 : 0;
    next.turn = opposite(turn);
    return next;
}
// Segunda etapa: simulo cada lance e descarto os que deixam o meu rei em xeque.
// Isso já cobre peça cravada, rei andando para casa atacada e o en passant que
// abre uma linha. Só validar o movimento da peça não garante que o lance vale.
std::vector<Move> Board::legalMoves() const {
    auto moves = pseudoMoves();
    // remove_if joga os lances que ficam para o começo e erase corta o resto.
    // turn aqui ainda é a cor de quem jogou, mesmo que na cópia a vez já tenha passado.
    moves.erase(std::remove_if(moves.begin(),moves.end(),[&](const Move& m) { return after(m).inCheck(turn); }),moves.end());
    return moves;
}
// Empate por material só nos casos básicos: rei contra rei, um único cavalo ou bispo,
// ou só bispos que andam em casas da mesma cor. Outras posições mortas não são detectadas.
bool Board::insufficientMaterial() const {
    int knights = 0, bishops = 0, bishopColor = -1;
    bool sameColor = true;
    for (int s = 0; s < 64; ++s) {
        char p = type(squares[s]);
        if (p == '.' || p == 'k') continue;
        if (p == 'n') ++knights;
        else if (p == 'b') {
            ++bishops;
            // Linha + coluna par ou ímpar indica a cor da casa.
            const int color = (s/8+s%8)%2;
            if (bishopColor != -1 && bishopColor != color) sameColor = false;
            bishopColor = color;
        } else return false; // Sobrou peão, torre ou dama: ainda dá para dar mate.
    }
    return (bishops == 0 && knights <= 1) || (knights == 0 && sameColor);
}
// Recursão: conta as posições no fim de cada sequência de lances. Na profundidade 1
// basta contar os lances, sem precisar simular um por um.
std::uint64_t perft(const Board& b, int depth) {
    if (depth <= 0) return 1;
    const auto moves = b.legalMoves();
    if (depth == 1) return moves.size();
    std::uint64_t nodes = 0;
    for (const auto& move : moves) nodes += perft(b.after(move),depth-1);
    return nodes;
}
} // namespace chess
