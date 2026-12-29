// The rules of chess, and somebody to play against.
#pragma once
#include <cstdint>
#include <vector>

namespace chess {
enum { PAWN = 1, KNIGHT, BISHOP, ROOK, QUEEN, KING };
struct Move { int8_t from = 0, to = 0, promo = 0; bool operator==(const Move& o) const { return from == o.from && to == o.to; } };
struct State {
    int8_t b[64];             // > 0 white, < 0 black; 0 = a1, 7 = h1
    bool white = true;        // whose turn
    uint8_t castle = 15;      // K Q k q
    int8_t ep = -1;           // the square behind a pawn that has just jumped
    int quiet = 0;            // half moves without a capture or a pawn
};
State start();
bool attacked(const State& s, int sq, bool byWhite);
bool check(const State& s);                    // is the one to move in check
State after(const State& s, const Move& m);
std::vector<Move> legal(const State& s);
int score(const State& s);                     // for the one to move, in hundredths of a pawn
int search(const State& s, int depth, int a, int b);
bool bare(const State& s);                     // nobody has enough left to win
}  // namespace chess
