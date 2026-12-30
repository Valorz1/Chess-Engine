#include "Search.h"

#include <algorithm>
#include <utility>

#include "../engine/Piece.h"

namespace chess {

namespace {
constexpr int kInfinity = Search::kMate + 1;
constexpr std::size_t kTableSize = 1u << 20;  // must be a power of two
}  // namespace

SearchSettings SearchSettings::forDifficulty(Difficulty d) {
    switch (d) {
        case Difficulty::Easy: return {1, 1000, 110, false};
        case Difficulty::Medium: return {3, 1500, 15, true};
        case Difficulty::Hard: break;
    }
    return {64, 2500, 0, true};
}

Search::Search() : rng_(std::random_device{}()), table_(kTableSize) {}

bool Search::outOfTime() {
    // Reading the clock is slow compared to visiting a node, so do it rarely.
    if (!aborted_ && (nodes_ & 1023) == 0) {
        aborted_ = stop_->load(std::memory_order_relaxed) ||
                   std::chrono::steady_clock::now() >= deadline_;
    }
    return aborted_;
}

// ----------------------------------------------------------- the root

SearchResult Search::findBestMove(Board board, const SearchSettings& settings,
                                  const std::atomic<bool>& stop) {
    board_ = std::move(board);
    stop_ = &stop;
    deadline_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(settings.timeLimitMs);
    aborted_ = false;
    nodes_ = 0;
    for (auto& k : killers_) k[0] = k[1] = Move{};
    for (auto& color : history_)
        for (auto& from : color)
            for (int& h : from) h = 0;

    SearchResult best;
    MoveList moves;
    for (const Move& m : board_.legalMoves()) {
        if (settings.exclude.isNone() || m != settings.exclude) moves.add(m);
    }
    if (moves.empty()) return best;
    best.move = moves[0];
    if (moves.size() == 1 && !settings.analysis) return best;

    if (settings.useBook) {
        const std::vector<Move> book = book_.movesFor(board_);
        if (!book.empty()) {
            best.move = book[std::uniform_int_distribution<std::size_t>(0, book.size() - 1)(rng_)];
            return best;
        }
    }

    if (settings.carelessness > 0) return chooseCarelessMove(moves, settings);

    // Iterative deepening: search 1 ply deep, then 2, then 3... Each round
    // tells the next which moves to try first, which makes alpha-beta cut far
    // more, and there is always a finished answer when time runs out.
    for (int depth = 1; depth <= std::min(settings.maxDepth, kMaxPly / 2); ++depth) {
        const auto front = std::find(moves.begin(), moves.end(), best.move) - moves.begin();
        for (int i = static_cast<int>(front); i > 0; --i) std::swap(moves[i], moves[i - 1]);

        int alpha = -kInfinity;
        for (int i = 0; i < moves.size(); ++i) {
            board_.makeMove(moves[i]);
            int score;
            if (i == 0) {
                score = -negamax(depth - 1, -kInfinity, kInfinity, 1, true);
            } else {
                score = -negamax(depth - 1, -alpha - 1, -alpha, 1, true);
                if (!aborted_ && score > alpha)
                    score = -negamax(depth - 1, -kInfinity, -alpha, 1, true);
            }
            board_.undoMove();
            if (aborted_) break;
            if (score > alpha) {
                alpha = score;
                best.move = moves[i];
                best.score = score;
                best.depth = depth;
            }
        }
        if (aborted_ || isMateScore(best.score)) break;
    }
    best.nodes = nodes_;
    best.line = mainLine(best.move);
    return best;
}

// Follows the best replies remembered in the transposition table.
std::vector<Move> Search::mainLine(const Move& first) {
    std::vector<Move> line;
    Move next = first;
    while (line.size() < 8) {
        const MoveList legal = board_.legalMoves();
        const auto it = std::find(legal.begin(), legal.end(), next);
        if (it == legal.end()) break;
        line.push_back(*it);
        board_.makeMove(*it);
        const Entry& entry = entryFor(board_.key());
        if (entry.key != board_.key() || (entry.bound != Bound::Exact && entry.bound != Bound::Lower))
            break;
        next = entry.move;
    }
    for (std::size_t i = 0; i < line.size(); ++i) board_.undoMove();
    return line;
}

// The easier levels score every move exactly at a shallow depth, then pick at
// random among those that look about as good as the best one.
SearchResult Search::chooseCarelessMove(MoveList& moves, const SearchSettings& settings) {
    std::vector<std::pair<int, Move>> scored;
    for (const Move& m : moves) {
        board_.makeMove(m);
        const int score = -negamax(settings.maxDepth - 1, -kInfinity, kInfinity, 1, true);
        board_.undoMove();
        if (aborted_) break;
        scored.push_back({score, m});
    }
    SearchResult result;
    result.move = moves[0];
    result.nodes = nodes_;
    result.depth = settings.maxDepth;
    if (scored.empty()) return result;

    int top = -kInfinity;
    for (const auto& s : scored) top = std::max(top, s.first);
    scored.erase(std::remove_if(scored.begin(), scored.end(),
                                [&](const auto& s) { return s.first < top - settings.carelessness; }),
                 scored.end());
    const auto& pick =
        scored[std::uniform_int_distribution<std::size_t>(0, scored.size() - 1)(rng_)];
    result.score = pick.first;
    result.move = pick.second;
    return result;
}

// ------------------------------------------------------ alpha-beta search

// Returns the score of the position for the side to move. `alpha` is what we
// are already sure of elsewhere, `beta` what the opponent can already hold us
// to. As soon as a move reaches beta, the opponent would avoid this position,
// so the rest of its moves need no look ("beta cutoff").
int Search::negamax(int depth, int alpha, int beta, int ply, bool allowNull) {
    if (outOfTime()) return 0;

    if (board_.repetitionCount() >= 2 || board_.insufficientMaterial()) return 0;

    const bool check = board_.inCheck();
    if (board_.halfmoveClock() >= 100) {
        return check && !board_.hasLegalMove() ? -kMate + ply : 0;
    }
    if (ply >= kMaxPly) return evaluator_.evaluate(board_);
    if (check) ++depth;  // never stop looking while in check
    if (depth <= 0) return quiescence(alpha, beta, ply);
    ++nodes_;

    // Have we met this position before, perhaps through another move order?
    // Mate scores are stored relative to the position, hence the ply shift.
    const bool narrow = beta - alpha == 1;
    Entry& entry = entryFor(board_.key());
    Move ttMove;
    if (entry.key == board_.key() && entry.bound != Bound::None) {
        ttMove = entry.move;
        if (narrow && entry.depth >= depth) {
            int score = entry.score;
            if (score > kMate - 1000) score -= ply;
            if (score < -kMate + 1000) score += ply;
            if (entry.bound == Bound::Exact || (entry.bound == Bound::Lower && score >= beta) ||
                (entry.bound == Bound::Upper && score <= alpha))
                return score;
        }
    }

    // Null-move pruning: if we could pass and still be too good, the opponent
    // will not allow this position. Unsafe with only pawns left, where having
    // to move can be a disadvantage (zugzwang).
    if (allowNull && narrow && !check && depth >= 3 && !isMateScore(beta) &&
        evaluator_.evaluate(board_) >= beta) {
        bool hasPiece = false;
        for (int sq = 0; sq < 64 && !hasPiece; ++sq) {
            const Cell& c = board_.at(sq);
            hasPiece = !c.empty() && c.color == board_.sideToMove() &&
                       c.type != PieceType::Pawn && c.type != PieceType::King;
        }
        if (hasPiece) {
            board_.makeNullMove();
            const int score = -negamax(depth - 3, -beta, -beta + 1, ply + 1, false);
            board_.undoNullMove();
            if (aborted_) return 0;
            if (score >= beta) return beta;
        }
    }

    MoveList moves;
    board_.pseudoLegalMoves(moves);
    int scores[256];
    scoreMoves(moves, scores, ttMove, ply);

    const int us = index(board_.sideToMove());
    const int originalAlpha = alpha;
    int best = -kInfinity;
    Move bestMove;
    int searched = 0;

    for (int i = 0; i < moves.size(); ++i) {
        pickNext(moves, scores, i);
        const Move move = moves[i];
        board_.makeMove(move);
        if (board_.leftKingInCheck()) {
            board_.undoMove();
            continue;
        }

        const bool quiet = !move.isCapture() && move.promotion == PieceType::None;
        int score;
        if (searched == 0) {
            score = -negamax(depth - 1, -beta, -alpha, ply + 1, true);
        } else {
            // Moves are sorted best first, so later ones are expected to fail.
            // Check that cheaply (narrow window, and less depth for late quiet
            // moves) and search properly only if one surprises us.
            int reduction = 0;
            if (quiet && !check && depth >= 3 && searched >= 4) reduction = searched >= 12 ? 2 : 1;
            score = -negamax(depth - 1 - reduction, -alpha - 1, -alpha, ply + 1, true);
            if (score > alpha && reduction > 0)
                score = -negamax(depth - 1, -alpha - 1, -alpha, ply + 1, true);
            if (score > alpha && score < beta)
                score = -negamax(depth - 1, -beta, -alpha, ply + 1, true);
        }
        board_.undoMove();
        if (aborted_) return 0;
        ++searched;

        if (score > best) {
            best = score;
            bestMove = move;
        }
        alpha = std::max(alpha, score);
        if (alpha >= beta) {
            if (quiet) {
                // Remember quiet moves that refute: they often work elsewhere.
                if (killers_[ply][0] != move) {
                    killers_[ply][1] = killers_[ply][0];
                    killers_[ply][0] = move;
                }
                int& h = history_[us][move.from][move.to];
                h = std::min(h + depth * depth, 100000);
            }
            break;
        }
    }

    if (searched == 0) return check ? -kMate + ply : 0;  // checkmate or stalemate

    int stored = best;
    if (stored > kMate - 1000) stored += ply;
    if (stored < -kMate + 1000) stored -= ply;
    entry.key = board_.key();
    entry.move = bestMove;
    entry.score = stored;
    entry.depth = static_cast<std::int8_t>(depth);
    entry.bound = best >= beta            ? Bound::Lower
                  : best <= originalAlpha ? Bound::Upper
                                          : Bound::Exact;
    return best;
}

// Stopping in the middle of an exchange would misjudge it badly (a queen that
// just took a defended pawn looks like a won pawn). So at the end of the main
// search, keep playing out captures until the position is calm.
int Search::quiescence(int alpha, int beta, int ply) {
    if (outOfTime()) return 0;
    ++nodes_;

    const int standPat = evaluator_.evaluate(board_);
    if (standPat >= beta || ply >= kMaxPly) return standPat;
    alpha = std::max(alpha, standPat);
    int best = standPat;

    MoveList moves;
    board_.pseudoLegalMoves(moves, true);
    int scores[256];
    scoreMoves(moves, scores, Move{}, ply);

    for (int i = 0; i < moves.size(); ++i) {
        pickNext(moves, scores, i);
        const Move move = moves[i];

        // Skip captures that cannot lift us to alpha even with luck.
        if (move.promotion == PieceType::None) {
            const PieceType victim =
                move.kind == MoveKind::EnPassant ? PieceType::Pawn : board_.at(move.to).type;
            if (standPat + Piece::of(victim).value() + 200 < alpha) continue;
        }
        board_.makeMove(move);
        if (board_.leftKingInCheck()) {
            board_.undoMove();
            continue;
        }
        const int score = -quiescence(-beta, -alpha, ply + 1);
        board_.undoMove();
        if (aborted_) return 0;

        best = std::max(best, score);
        alpha = std::max(alpha, score);
        if (alpha >= beta) break;
    }
    return best;
}

// ---------------------------------------------------------- move ordering

int Search::scoreMove(const Move& m, const Move& ttMove, int ply) const {
    if (m == ttMove) return 2000000;
    if (m.isCapture() || m.promotion != PieceType::None) {
        // Most valuable victim first, taken by the least valuable attacker.
        int score = 1000000;
        if (m.isCapture()) {
            const PieceType victim =
                m.kind == MoveKind::EnPassant ? PieceType::Pawn : board_.at(m.to).type;
            score += 16 * index(victim) - index(board_.at(m.from).type);
        }
        return score + 100 * index(m.promotion);
    }
    if (m == killers_[ply][0]) return 900000;
    if (m == killers_[ply][1]) return 800000;
    return history_[index(board_.sideToMove())][m.from][m.to];
}

void Search::scoreMoves(const MoveList& moves, int* scores, const Move& ttMove, int ply) const {
    for (int i = 0; i < moves.size(); ++i) scores[i] = scoreMove(moves[i], ttMove, ply);
}

// One step of selection sort. A cutoff usually comes within the first moves,
// so sorting the whole list up front would be wasted work.
void Search::pickNext(MoveList& moves, int* scores, int from) {
    int best = from;
    for (int i = from + 1; i < moves.size(); ++i) {
        if (scores[i] > scores[best]) best = i;
    }
    std::swap(moves[from], moves[best]);
    std::swap(scores[from], scores[best]);
}

}  // namespace chess
