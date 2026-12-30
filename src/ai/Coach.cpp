#include "Coach.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>

#include "../engine/Notation.h"
#include "../engine/Piece.h"

namespace chess {

namespace {

constexpr int kWorthwhile = 80;  // just under a pawn: smaller gains are noise

std::string pieceName(PieceType t) {
    static const char* const names[] = {"", "pawn", "knight", "bishop", "rook", "queen", "king"};
    return names[index(t)];
}

int valueOf(PieceType t) { return t == PieceType::None ? 0 : Piece::of(t).value(); }

// "knight on f3"
std::string pieceOn(const Board& board, int sq) {
    return pieceName(board.at(sq).type) + " on " + squareName(sq);
}

PieceType victimOf(const Board& before, const Move& m) {
    if (!m.isCapture()) return PieceType::None;
    return m.kind == MoveKind::EnPassant ? PieceType::Pawn : before.at(m.to).type;
}

// How much `attacker` could win on each square of the other side if it were on
// move. All zero if the other side is in check, since it must answer that first.
std::array<int, 64> dangers(Board& board, Color attacker) {
    std::array<int, 64> gain{};
    const bool pass = board.sideToMove() != attacker;
    if (pass) {
        if (board.inCheck()) return gain;
        board.makeNullMove();
    }
    for (int sq = 0; sq < 64; ++sq) {
        const Cell& c = board.at(sq);
        if (c.empty() || c.color == attacker || c.type == PieceType::King) continue;
        if (board.isAttacked(sq, attacker)) gain[sq] = exchangeGain(board, sq);
    }
    if (pass) board.undoNullMove();
    return gain;
}

// Squares with enemy pieces that the piece on `from` attacks.
std::vector<int> targetsOf(const Board& board, int from) {
    MoveList captures;
    Piece::of(board.at(from).type).generateMoves(board, from, captures, true);
    std::vector<int> squares;
    for (const Move& m : captures) {
        if (board.at(m.to).empty()) continue;  // en passant, or a promotion push
        if (std::find(squares.begin(), squares.end(), m.to) == squares.end()) squares.push_back(m.to);
    }
    return squares;
}

// The targets of a fork by the piece on `from`: at least two enemy pieces, each
// of them the king, worth more than the attacker, or undefended.
std::vector<int> forkTargets(const Board& board, int from) {
    const Cell attacker = board.at(from);
    if (attacker.type == PieceType::King) return {};
    std::vector<int> result;
    for (int sq : targetsOf(board, from)) {
        const Cell& c = board.at(sq);
        if (c.type == PieceType::Pawn) continue;
        if (c.type == PieceType::King || valueOf(c.type) > valueOf(attacker.type) + 50 ||
            !board.isAttacked(sq, c.color))
            result.push_back(sq);
    }
    std::sort(result.begin(), result.end(), [&](int a, int b) {
        return index(board.at(a).type) > index(board.at(b).type);
    });
    if (result.size() < 2) result.clear();
    return result;
}

bool isPassedPawn(const Board& board, int sq) {
    const Color us = board.at(sq).color;
    const int forward = us == Color::White ? 1 : -1;
    for (int file = fileOf(sq) - 1; file <= fileOf(sq) + 1; ++file) {
        for (int rank = rankOf(sq) + forward; rank >= 0 && rank < 8; rank += forward) {
            if (onBoard(file, rank) &&
                board.at(makeSquare(file, rank)).is(PieceType::Pawn, opposite(us)))
                return false;
        }
    }
    return true;
}

int count(const Board& board, PieceType type) {
    int n = 0;
    for (int sq = 0; sq < 64; ++sq) n += board.at(sq).type == type;
    return n;
}

int centreDistance(int sq) {
    return std::max(3 - fileOf(sq), fileOf(sq) - 4) + std::max(3 - rankOf(sq), rankOf(sq) - 4);
}

// The first one or two ideas as one phrase: "developing a knight and ...".
std::string joined(const std::vector<Idea>& ideas) {
    if (ideas.empty()) return {};
    if (ideas.size() == 1) return ideas[0].phrase;
    return ideas[0].phrase + " and " + ideas[1].phrase;
}

int movesToMate(int score) { return (Search::kMate - std::abs(score) + 1) / 2; }

}  // namespace

const char* gradeName(Grade g) {
    static const char* const names[] = {"Brilliant", "Great", "Tricky",     "Book",
                                        "Best",      "Excellent", "Good",   "Inaccuracy",
                                        "Mistake",   "Miss",      "Blunder"};
    return names[static_cast<int>(g)];
}

std::string Voice::possessive(Color owner) const {
    if (coach) return owner == *coach ? "my " : "your ";
    return owner == Color::White ? "White's " : "Black's ";
}

std::string Voice::subject(Color side) const {
    if (coach) return side == *coach ? "I" : "you";
    return side == Color::White ? "White" : "Black";
}

std::string Voice::object(Color side) const {
    if (coach) return side == *coach ? "me" : "you";
    return side == Color::White ? "White" : "Black";
}

std::string Voice::doing(Color side) const {
    if (coach) return side == *coach ? "I'm " : "You're ";
    return side == Color::White ? "White is " : "Black is ";
}

int exchangeGain(Board& board, int square) {
    const Cell victim = board.at(square);
    if (victim.empty() || victim.color == board.sideToMove()) return 0;

    // Capture with the least valuable piece that legally can.
    MoveList moves;
    board.pseudoLegalMoves(moves, true);
    Move capture;
    int cheapest = 100;
    for (const Move& m : moves) {
        if (m.to != square || !m.isCapture() || m.kind == MoveKind::EnPassant) continue;
        const int cost = index(board.at(m.from).type) * 10 - index(m.promotion);
        if (cost >= cheapest) continue;
        board.makeMove(m);
        const bool legal = !board.leftKingInCheck();
        board.undoMove();
        if (legal) {
            cheapest = cost;
            capture = m;
        }
    }
    if (capture.isNone()) return 0;

    board.makeMove(capture);
    int gain = valueOf(victim.type) - exchangeGain(board, square);
    board.undoMove();
    if (capture.promotion != PieceType::None)
        gain += valueOf(capture.promotion) - valueOf(PieceType::Pawn);
    return std::max(0, gain);
}

// ------------------------------------------------------------------ ideas

std::vector<Idea> findIdeas(Board board, const Move& move, Voice voice) {
    using Kind = Idea::Kind;
    std::vector<Idea> ideas;
    const auto add = [&](Kind k, const std::string& phrase) { ideas.push_back({k, phrase}); };

    const Color mover = board.sideToMove();
    const Color enemy = opposite(mover);
    const std::string their = voice.possessive(enemy);
    const PieceType type = board.at(move.from).type;
    const std::string name = pieceName(type);
    const PieceType victim = victimOf(board, move);
    const std::string victimText = victim == PieceType::None ? "" : their + pieceName(victim);
    const Move last = board.lastMove();
    const std::array<int, 64> before = dangers(board, enemy);
    const bool opening = board.fullmoveNumber() <= 12;
    const bool endgame = count(board, PieceType::Queen) == 0;

    board.makeMove(move);
    const bool check = board.inCheck();
    if (check && !board.hasLegalMove()) return {{Kind::Mate, "giving checkmate"}};

    const int retake = exchangeGain(board, move.to);
    const int promoted = move.promotion == PieceType::None ? 0 : valueOf(move.promotion) - 100;
    const int net = valueOf(victim) + promoted - retake;
    const bool recapture = move.isCapture() && last.isCapture() && last.to == move.to;

    if (move.promotion != PieceType::None && retake < kWorthwhile)
        add(Kind::Promotion, "promoting to a " + pieceName(move.promotion));
    if (recapture) {
        add(Kind::Recapture, "taking back on " + squareName(move.to));
    } else if (move.isCapture() && promoted == 0 && net >= kWorthwhile) {
        add(Kind::WinsMaterial, "winning " + victimText);
    }

    const std::vector<int> fork = retake < kWorthwhile ? forkTargets(board, move.to) : std::vector<int>{};
    if (!fork.empty()) {
        add(Kind::Fork, "attacking " + their + pieceName(board.at(fork[0]).type) + " and " +
                            pieceName(board.at(fork[1]).type) + " at the same time");
    } else if (check) {
        add(Kind::Check, "giving check");
    } else if (retake < kWorthwhile) {
        // Does the piece that moved now threaten to win something?
        const std::array<int, 64> threats = dangers(board, mover);
        int target = kNoSquare;
        for (int sq : targetsOf(board, move.to)) {
            if (threats[sq] >= kWorthwhile && (target == kNoSquare || threats[sq] > threats[target]))
                target = sq;
        }
        if (target != kNoSquare) add(Kind::Attack, "attacking " + their + pieceOn(board, target));
    }

    if (before[move.from] >= kWorthwhile && retake < kWorthwhile && !move.isCapture())
        add(Kind::Escape, "moving the " + name + " out of danger");
    int saved = kNoSquare;
    for (int sq = 0; sq < 64; ++sq) {
        if (sq == move.from || before[sq] < kWorthwhile || board.at(sq).empty()) continue;
        if (board.at(sq).color != mover || exchangeGain(board, sq) >= kWorthwhile) continue;
        if (saved == kNoSquare || before[sq] > before[saved]) saved = sq;
    }
    if (saved != kNoSquare) add(Kind::Defend, "protecting the " + pieceOn(board, saved));

    if (move.kind == MoveKind::Castle) add(Kind::Castle, "bringing the king to safety");
    const int homeRank = mover == Color::White ? 0 : 7;
    if (opening && (type == PieceType::Knight || type == PieceType::Bishop) &&
        rankOf(move.from) == homeRank && rankOf(move.to) != homeRank)
        add(Kind::Develop, "developing a " + name);
    if (move.isCapture() && !recapture && std::abs(net) < kWorthwhile)
        add(Kind::Trade, victim == type ? "trading " + name + "s"
                                        : "trading a " + name + " for " + victimText);
    if (opening && type == PieceType::Pawn && fileOf(move.to) >= 2 && fileOf(move.to) <= 4 &&
        move.kind == MoveKind::DoublePush)
        add(Kind::Centre, "claiming space in the centre");
    if (type == PieceType::Rook && !check) {
        bool open = fileOf(move.from) != fileOf(move.to);
        for (int rank = 0; rank < 8; ++rank)
            open = open && board.at(makeSquare(fileOf(move.to), rank)).type != PieceType::Pawn;
        if (open) add(Kind::OpenFile, "putting the rook on an open file");
    }
    if (type == PieceType::Pawn && move.promotion == PieceType::None && isPassedPawn(board, move.to) &&
        retake < kWorthwhile && !opening)
        add(Kind::PassedPawn, "advancing a passed pawn");
    if (type == PieceType::King && endgame && centreDistance(move.to) < centreDistance(move.from))
        add(Kind::ActiveKing, "bringing the king towards the centre");
    if (net <= -200) add(Kind::Sacrifice, "offering the " + name);
    return ideas;
}

// ------------------------------------------------------------- judgement

double Coach::winChance(int score) {
    if (Search::isMateScore(score)) return score > 0 ? 1.0 : 0.0;
    return 1.0 / (1.0 + std::exp(-0.00368 * score));
}

double Coach::accuracy(double winLoss) {
    return std::clamp(103.17 * std::exp(-4.354 * winLoss) - 3.17, 0.0, 100.0);
}

SearchResult Coach::study(const Board& board, const std::atomic<bool>& stop) {
    return search_.findBestMove(board, {12, pace_, 0, false, true}, stop);
}

SearchResult Coach::studyLine(const Board& board, const std::atomic<bool>& stop) {
    SearchResult result = study(board, stop);
    Board end = board;
    for (const Move& m : result.line) end.makeMove(m);
    while (result.line.size() < 5 && !stop && end.hasLegalMove()) {
        const Move next = search_.findBestMove(end, {8, 80, 0, false, true}, stop).move;
        result.line.push_back(next);
        end.makeMove(next);
    }
    return result;
}

// What the position would be worth without its best move.
int Coach::secondBest(const Board& board, const SearchResult& best, const std::atomic<bool>& stop) {
    SearchSettings settings{std::max(1, best.depth - 2), pace_ / 2, 0, false, true};
    settings.exclude = best.move;
    const SearchResult second = search_.findBestMove(board, settings, stop);
    return second.move.isNone() ? best.score : second.score;
}

// Does the move leave the opponent a piece to take, for clearly less in return?
bool Coach::isSacrifice(const Board& before, const Move& move) const {
    const Color mover = before.sideToMove();
    Board after = before;
    after.makeMove(move);
    int offered = 0;
    for (int sq = 0; sq < 64; ++sq) {
        const Cell& c = after.at(sq);
        if (c.empty() || c.color != mover || c.type == PieceType::Pawn || c.type == PieceType::King)
            continue;
        offered = std::max(offered, exchangeGain(after, sq));
    }
    return offered - valueOf(victimOf(before, move)) >= 200;
}

Review Coach::review(const Board& before, const Move& move,
                     const std::optional<SearchResult>& known, bool opportunity, Voice voice,
                     const std::atomic<bool>& stop) {
    const SearchResult best = known ? *known : study(before, stop);
    const Color player = before.sideToMove();
    const bool isBest = move == best.move;
    Review review;

    Board after = before;
    const bool onlyMove = after.legalMoves().size() == 1;
    after.makeMove(move);
    const bool stalemate = !after.hasLegalMove() && !after.inCheck();

    // Score the move played. The best move already has one; any other is
    // searched to the same depth, so that the two can be compared.
    SearchResult reply;
    if (!after.hasLegalMove()) {
        review.score = stalemate ? 0 : Search::kMate - 1;
    } else if (after.insufficientMaterial() || after.repetitionCount() >= 3 ||
               after.halfmoveClock() >= 100) {
        review.score = 0;
    } else if (isBest) {
        review.score = best.score;
    } else {
        reply = search_.findBestMove(
            after, {std::max(1, best.depth - 1), pace_ * 3 / 2, 0, false, true}, stop);
        review.score = -reply.score;
    }
    const double chanceBefore = winChance(best.score), chanceAfter = winChance(review.score);
    review.winLoss = isBest ? 0.0 : std::max(0.0, chanceBefore - chanceAfter);

    const std::vector<Move> book = book_.movesFor(before);
    const std::vector<Idea> ideas = findIdeas(before, move, voice);
    const auto has = [&](Idea::Kind kind) {
        return std::any_of(ideas.begin(), ideas.end(), [&](const Idea& i) { return i.kind == kind; });
    };
    const bool missedMate = Search::isMateScore(best.score) && best.score > 0 &&
                            !(Search::isMateScore(review.score) && review.score > 0);

    if (std::find(book.begin(), book.end(), move) != book.end()) {
        review.grade = Grade::Book;
        review.winLoss = 0;
    } else if (isBest || review.score >= Search::kMate - 1) {
        review.grade = Grade::Best;
    } else if (missedMate) {
        // Still fine otherwise: a missed chance. Now worse, or a draw: a blunder.
        review.grade = review.score >= 0 && !stalemate ? Grade::Miss : Grade::Blunder;
    } else if (review.winLoss <= 0.02) {
        review.grade = Grade::Excellent;
    } else if (review.winLoss <= 0.05) {
        review.grade = Grade::Good;
    } else if (review.winLoss <= 0.10) {
        review.grade = Grade::Inaccuracy;
    } else if (opportunity && chanceAfter >= 0.45) {
        review.grade = Grade::Miss;
    } else if (review.winLoss <= 0.20) {
        review.grade = Grade::Mistake;
    } else {
        review.grade = Grade::Blunder;
    }

    // Three grades need a closer look at what else was possible.
    const bool routine = onlyMove || has(Idea::Kind::Mate) || has(Idea::Kind::Recapture);
    if ((review.grade == Grade::Best || review.grade == Grade::Excellent) && !routine) {
        if (chanceAfter >= 0.5 && isSacrifice(before, move)) {
            // No credit if a quieter move was winning anyway.
            if (winChance(secondBest(before, best, stop)) < 0.97) review.grade = Grade::Brilliant;
        } else if (isBest && chanceAfter >= 0.4 && !has(Idea::Kind::WinsMaterial) &&
                   chanceAfter - winChance(secondBest(before, best, stop)) >= 0.15) {
            review.grade = Grade::Great;
        }
    } else if ((review.grade == Grade::Good || review.grade == Grade::Inaccuracy) &&
               !reply.move.isNone() && !reply.move.isCapture() && chanceAfter >= 0.35 &&
               winChance(reply.score) - winChance(secondBest(after, reply, stop)) >= 0.20) {
        review.grade = Grade::Tricky;
    }

    if (isError(review.grade)) {
        review.comment = whatWentWrong(before, move, best, reply, review.score, review.grade, voice);
    } else {
        const std::string phrase = joined(ideas);
        const std::string opening = book_.nameOf(after);
        if (!opening.empty()) review.comment = "This is the " + opening + ". ";
        if (review.grade == Grade::Brilliant) review.comment += "A sacrifice that works! ";
        if (review.grade == Grade::Great) review.comment += "The one move that really works here. ";
        if (review.grade == Grade::Tricky)
            review.comment += "Not the strongest, but it leaves " + voice.object(opposite(player)) +
                              " only one good answer. ";
        if (onlyMove) review.comment += "It was the only legal move.";
        else if (!phrase.empty()) review.comment += voice.doing(player) + phrase + ".";
        else if (review.comment.empty())
            review.comment = review.grade == Grade::Book ? "A well-known opening move."
                                                         : "A sound move that keeps the position in order.";
        while (review.comment.back() == ' ') review.comment.pop_back();
    }
    if (!isBest && (isError(review.grade) || review.grade == Grade::Good || review.grade == Grade::Tricky)) {
        std::string phrase = joined(findIdeas(before, best.move, voice));
        if (missedMate && movesToMate(best.score) > 1) phrase = "forcing checkmate";
        review.correction = moveToSan(before, best.move) +
                            (isError(review.grade) ? " was better" : " was a little stronger") +
                            (phrase.empty() ? "." : ", " + phrase + ".");
    }
    return review;
}

std::string Coach::whatWentWrong(const Board& before, const Move& move, const SearchResult& best,
                                 const SearchResult& reply, int scoreAfter, Grade grade,
                                 Voice voice) const {
    const Color player = before.sideToMove(), opponent = opposite(player);
    const std::string they = voice.subject(opponent), them = voice.object(opponent);
    const std::string your = voice.possessive(player), their = voice.possessive(opponent);
    std::string You = voice.subject(player);
    You[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(You[0])));

    Board after = before;
    after.makeMove(move);

    if (!after.hasLegalMove()) return "This is stalemate, so the game is a draw.";
    if (Search::isMateScore(scoreAfter) && scoreAfter < 0) {
        const int n = movesToMate(scoreAfter);
        return "This lets " + them + (n <= 1 ? " give checkmate on the next move."
                                             : " force checkmate in " + std::to_string(n) + " moves.");
    }
    if (Search::isMateScore(best.score) && best.score > 0) {
        const int n = movesToMate(best.score);
        return You + (n <= 1 ? " had checkmate in one move here."
                             : " had a forced checkmate in " + std::to_string(n) + " moves here.");
    }

    // Does the best reply win something at once? (A miss is about the chance
    // that was there, so for that grade look at the other side first.)
    if (!reply.move.isNone() && grade != Grade::Miss) {
        const std::string san = moveToSan(after, reply.move);
        if (reply.move.isCapture() && reply.move.kind != MoveKind::EnPassant &&
            exchangeGain(after, reply.move.to) >= kWorthwhile)
            return "Now " + they + " can win " + your + pieceOn(after, reply.move.to) + " with " + san + ".";
        for (const Idea& idea : findIdeas(after, reply.move, voice)) {
            if (idea.kind == Idea::Kind::Fork || idea.kind == Idea::Kind::Attack)
                return "This allows " + san + ", " + idea.phrase + ".";
        }
    }

    const auto stillInDanger = [&] {
        const std::array<int, 64> gains = dangers(after, opponent);
        return *std::max_element(gains.begin(), gains.end()) >= kWorthwhile;
    };

    // Or did the player pass up a chance?
    for (const Idea& idea : findIdeas(before, best.move, voice)) {
        if (idea.kind == Idea::Kind::WinsMaterial)
            return You + " missed a chance to win " + idea.phrase.substr(std::string("winning ").size()) + ".";
        if (idea.kind == Idea::Kind::Fork) return You + " missed a fork.";
        if (idea.kind == Idea::Kind::Recapture) return You + " could have taken back first.";
        if ((idea.kind == Idea::Kind::Escape || idea.kind == Idea::Kind::Defend) && stillInDanger())
            return "One of " + your + "pieces was in danger, and this doesn't solve it.";
    }

    if (grade == Grade::Miss) return "There was a chance to punish " + their + "last move.";
    if (best.score >= 100 && scoreAfter < 50) return "This gives away most of " + your + "advantage.";
    if (best.score > -50 && scoreAfter <= -50) return "This hands " + them + " the better position.";
    return "This makes " + their + "game easier than it needs to be.";
}

// --------------------------------------------------------------- talking

std::string Coach::explainOwnMove(const Board& before, const Move& move) const {
    const Color coach = before.sideToMove();
    const std::vector<Idea> ideas = findIdeas(before, move, Voice{coach});
    Board after = before;
    after.makeMove(move);

    std::string text;
    const std::string opening = book_.nameOf(after);
    if (!opening.empty()) text = "This is the " + opening + ". ";
    const std::string phrase = joined(ideas);
    if (!phrase.empty()) text += "I'm " + phrase + ".";
    else if (opening.empty()) text = "I'm improving my position.";

    // Warn about the biggest threat, unless the sentence above names it already.
    const std::array<int, 64> threats = dangers(after, coach);
    const auto worst = std::max_element(threats.begin(), threats.end());
    if (*worst >= kWorthwhile) {
        const int sq = static_cast<int>(worst - threats.begin());
        if (phrase.find("on " + squareName(sq)) == std::string::npos &&
            phrase.find("same time") == std::string::npos)
            text += " Watch your " + pieceOn(after, sq) + ".";
    }
    return text;
}

Hint Coach::hint(const Board& board, const SearchResult& study) {
    using Kind = Idea::Kind;
    const Move best = study.move;
    Hint hint;
    hint.best = best;
    hint.piece = "Look at your " + pieceOn(board, best.from) + ".";
    hint.move = "Play " + moveToSan(board, best) + ".";

    if (Search::isMateScore(study.score) && study.score > 0) {
        hint.idea = "There is a forced checkmate here. Look at every check.";
        return hint;
    }
    const std::vector<Idea> ideas = findIdeas(board, best, Voice{opposite(board.sideToMove())});
    if (ideas.empty()) {
        hint.idea = "Nothing is urgent. Which of your pieces could stand on a better square?";
        return hint;
    }
    switch (ideas[0].kind) {
        case Kind::Mate: hint.idea = "You can give checkmate right now."; break;
        case Kind::Promotion: hint.idea = "One of your pawns is ready to promote."; break;
        case Kind::WinsMaterial: hint.idea = "You can win one of my pieces. Which one is not protected well enough?"; break;
        case Kind::Fork: hint.idea = "Look for a move that attacks two of my pieces at once."; break;
        case Kind::Recapture: hint.idea = "I just captured something. Can you take back?"; break;
        case Kind::Check: hint.idea = "A check is strong here."; break;
        case Kind::Attack: hint.idea = "You can gain time by attacking one of my pieces."; break;
        case Kind::Escape:
        case Kind::Defend: hint.idea = "One of your pieces is in danger. Make it safe."; break;
        case Kind::Castle: hint.idea = "Think about the safety of your king."; break;
        case Kind::Develop: hint.idea = "Bring another piece into the game."; break;
        case Kind::Trade: hint.idea = "An exchange of pieces would suit you."; break;
        case Kind::Centre: hint.idea = "Use a pawn to fight for the centre."; break;
        case Kind::OpenFile: hint.idea = "One of your rooks could be more active."; break;
        case Kind::PassedPawn: hint.idea = "No pawn of mine can stop one of yours. Push it."; break;
        case Kind::ActiveKing: hint.idea = "In the endgame, the king is a strong piece. Use it."; break;
        case Kind::Sacrifice: hint.idea = "Sometimes giving up a piece is worth it."; break;
    }
    return hint;
}

}  // namespace chess
