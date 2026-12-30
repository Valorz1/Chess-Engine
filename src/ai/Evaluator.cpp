#include "Evaluator.h"

#include <algorithm>
#include <cstdlib>

#include "../engine/Piece.h"

namespace chess {

namespace {

// piece-square tables: a bonus or penalty for each piece on each square. They
// are drawn as White sees the board (rank 8 on the top line, a-file on the left).
using Table = int[64];

const Table kPawnMiddle = {
      0,   0,   0,   0,   0,   0,   0,   0,
     45,  50,  50,  50,  50,  50,  50,  45,
     12,  15,  22,  32,  32,  22,  15,  12,
      4,   6,  12,  26,  26,  10,   6,   4,
      0,   2,   8,  24,  24,   0,   2,   0,
      4,   0,  -4,   4,   4,  -8,   0,   4,
      4,   8,   6, -20, -20,  10,   8,   4,
      0,   0,   0,   0,   0,   0,   0,   0};

const Table kPawnEnd = {
      0,   0,   0,   0,   0,   0,   0,   0,
     80,  80,  80,  80,  80,  80,  80,  80,
     50,  50,  48,  46,  46,  48,  50,  50,
     26,  26,  24,  22,  22,  24,  26,  26,
     12,  12,  10,  10,  10,  10,  12,  12,
      4,   4,   4,   4,   4,   4,   4,   4,
      0,   0,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0};

const Table kKnight = {
    -48, -36, -28, -26, -26, -28, -36, -48,
    -34, -16,   0,   4,   4,   0, -16, -34,
    -26,   4,  14,  18,  18,  14,   4, -26,
    -24,   6,  18,  24,  24,  18,   6, -24,
    -24,   4,  16,  22,  22,  16,   4, -24,
    -26,   4,  12,  14,  14,  12,   4, -26,
    -34, -16,   0,   6,   6,   0, -16, -34,
    -48, -30, -26, -24, -24, -26, -30, -48};

const Table kBishop = {
    -18, -10, -10, -10, -10, -10, -10, -18,
    -10,   2,   2,   2,   2,   2,   2, -10,
     -8,   4,   8,  10,  10,   8,   4,  -8,
     -6,   8,  10,  14,  14,  10,   8,  -6,
     -6,   6,  14,  14,  14,  14,   6,  -6,
     -6,  10,  10,  10,  10,  10,  10,  -6,
     -8,  12,   4,   6,   6,   4,  12,  -8,
    -18,  -8, -14,  -8,  -8, -14,  -8, -18};

const Table kRook = {
      4,   6,   8,  10,  10,   8,   6,   4,
     12,  16,  16,  18,  18,  16,  16,  12,
     -4,   0,   2,   4,   4,   2,   0,  -4,
     -4,   0,   2,   4,   4,   2,   0,  -4,
     -4,   0,   2,   4,   4,   2,   0,  -4,
     -4,   0,   2,   4,   4,   2,   0,  -4,
     -6,   0,   2,   4,   4,   2,   0,  -6,
     -4,   0,   6,  10,  10,   8,   0,  -4};

const Table kQueen = {
    -16,  -8,  -6,  -4,  -4,  -6,  -8, -16,
     -8,   0,   2,   2,   2,   2,   0,  -8,
     -6,   2,   6,   6,   6,   6,   2,  -6,
     -4,   2,   6,   8,   8,   6,   2,  -4,
     -4,   2,   6,   8,   8,   6,   2,  -4,
     -6,   4,   6,   6,   6,   6,   2,  -6,
     -8,   0,   4,   4,   4,   2,   0,  -8,
    -16,  -8,  -6,   2,  -2,  -8,  -8, -16};

// while queens are on, the king belongs behind its pawns...
const Table kKingMiddle = {
    -40, -45, -50, -55, -55, -50, -45, -40,
    -40, -45, -50, -55, -55, -50, -45, -40,
    -40, -45, -50, -55, -55, -50, -45, -40,
    -40, -45, -50, -55, -55, -50, -45, -40,
    -30, -35, -40, -45, -45, -40, -35, -30,
    -14, -20, -26, -30, -30, -26, -20, -14,
     12,  12,  -6, -16, -16, -10,  12,  12,
     18,  32,  14, -10,   0,  -4,  34,  20};

// ...but in the endgame it should fight for the centre.
const Table kKingEnd = {
    -50, -34, -24, -18, -18, -24, -34, -50,
    -30, -14,  -4,   2,   2,  -4, -14, -30,
    -20,  -2,  18,  26,  26,  18,  -2, -20,
    -16,   2,  26,  36,  36,  26,   2, -16,
    -16,   0,  24,  34,  34,  24,   0, -16,
    -20,  -4,  14,  22,  22,  14,  -4, -20,
    -30, -16,   0,   2,   2,   0, -16, -30,
    -50, -34, -26, -24, -24, -26, -34, -50};

struct TablePair {
    const Table* middle;
    const Table* end;
};

const TablePair kTables[7] = {
    {&kPawnMiddle, &kPawnEnd}, {&kPawnMiddle, &kPawnEnd}, {&kKnight, &kKnight},
    {&kBishop, &kBishop},      {&kRook, &kRook},          {&kQueen, &kQueen},
    {&kKingMiddle, &kKingEnd}};

// Bonus for a passed pawn by how many ranks it has advanced.
constexpr int kPassedMiddle[8] = {0, 2, 4, 10, 22, 40, 60, 0};
constexpr int kPassedEnd[8] = {0, 8, 14, 28, 50, 85, 130, 0};

// How much each piece type counts towards "this is still the middlegame".
constexpr int kPhaseWeight[7] = {0, 0, 1, 1, 2, 4, 0};
constexpr int kFullPhase = 24;

}  // namespace

int Evaluator::evaluate(const Board& board) const {
    // Middlegame and endgame scores are kept apart (White minus Black) and
    // blended at the end according to how much material is left.
    int middle = 0, end = 0, phase = 0;
    int bishops[2] = {0, 0};

    // Pawn structure: pawns per file, and the most and least advanced ranks.
    int pawns[2][8] = {};
    int lowest[2][8], highest[2][8];
    for (int c = 0; c < 2; ++c)
        for (int f = 0; f < 8; ++f) {
            lowest[c][f] = 8;
            highest[c][f] = -1;
        }
    for (int sq = 8; sq < 56; ++sq) {
        const Cell& cell = board.at(sq);
        if (cell.type != PieceType::Pawn) continue;
        const int c = index(cell.color), f = fileOf(sq), r = rankOf(sq);
        ++pawns[c][f];
        lowest[c][f] = std::min(lowest[c][f], r);
        highest[c][f] = std::max(highest[c][f], r);
    }

    for (int sq = 0; sq < 64; ++sq) {
        const Cell& cell = board.at(sq);
        if (cell.empty()) continue;
        const bool white = cell.color == Color::White;
        const int sign = white ? 1 : -1;
        const int us = index(cell.color), them = 1 - us;
        const int file = fileOf(sq), rank = rankOf(sq);
        const int row = white ? sq ^ 56 : sq;  // the tables start at rank 8
        const TablePair& tables = kTables[index(cell.type)];
        const int value = Piece::of(cell.type).value();
        phase += kPhaseWeight[index(cell.type)];

        int m = value + (*tables.middle)[row];
        int e = value + (*tables.end)[row];

        switch (cell.type) {
            case PieceType::Pawn: {
                if (pawns[us][file] > 1) { m -= 8; e -= 14; }
                const bool leftFriend = file > 0 && pawns[us][file - 1];
                const bool rightFriend = file < 7 && pawns[us][file + 1];
                if (!leftFriend && !rightFriend) { m -= 10; e -= 14; }

                bool passed = true;
                for (int f = std::max(0, file - 1); f <= std::min(7, file + 1); ++f) {
                    if (!pawns[them][f]) continue;
                    if (white ? highest[them][f] > rank : lowest[them][f] < rank) passed = false;
                }
                if (passed) {
                    const int advanced = white ? rank : 7 - rank;
                    m += kPassedMiddle[advanced];
                    e += kPassedEnd[advanced];
                }
                break;
            }
            case PieceType::Bishop:
                ++bishops[us];
                break;
            case PieceType::Rook:
                if (!pawns[us][file]) {
                    m += pawns[them][file] ? 10 : 20;
                    e += 8;
                }
                break;
            case PieceType::King:
                // Missing pawns in front of the king are a danger.
                for (int f = std::max(0, file - 1); f <= std::min(7, file + 1); ++f) {
                    if (!pawns[us][f]) m -= pawns[them][f] ? 14 : 22;
                }
                break;
            default:
                break;
        }
        middle += sign * m;
        end += sign * e;
    }

    // two bishops cover both square colours and work well together.
    const int pair = (bishops[0] >= 2) - (bishops[1] >= 2);
    middle += 25 * pair;
    end += 45 * pair;

    phase = std::min(phase, kFullPhase);
    int score = (middle * phase + end * (kFullPhase - phase)) / kFullPhase;

    // help the AI finish won endgames: with no pawns left, drive the losing
    // king to the edge and bring our own king closer.
    if (phase <= 8 && std::abs(end) > 400) {
        const Color winner = end > 0 ? Color::White : Color::Black;
        const int loserKing = board.kingSquare(opposite(winner));
        const int winnerKing = board.kingSquare(winner);
        const int fromCentre =
            std::max(3 - fileOf(loserKing), fileOf(loserKing) - 4) +
            std::max(3 - rankOf(loserKing), rankOf(loserKing) - 4);
        const int distance = std::abs(fileOf(loserKing) - fileOf(winnerKing)) +
                             std::abs(rankOf(loserKing) - rankOf(winnerKing));
        const int bonus = 10 * fromCentre + 4 * (14 - distance);
        score += winner == Color::White ? bonus : -bonus;
    }

    const int tempo = 10;  // having the move is a small advantage
    return (board.sideToMove() == Color::White ? score : -score) + tempo;
}

}  // namespace chess
