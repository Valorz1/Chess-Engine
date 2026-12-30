// Coach.h - judges the player's moves and explains them in words.
//
// the judgement comes from the search. The words come from simple checks on the
// position ("does this piece now attack two others?"), so every sentence is
// something the coach has verified on the board.
#pragma once

#include <atomic>
#include <optional>
#include <string>
#include <vector>

#include "OpeningBook.h"
#include "Search.h"

namespace chess {

enum class Grade {
    Brilliant,   // a sound sacrifice
    Great,       // the only good move, and not an obvious one
    Tricky,      // not the best, but it leaves the opponent one good answer
    Book,        // a known opening move
    Best,
    Excellent,
    Good,
    Inaccuracy,
    Mistake,
    Miss,        // passes up a chance the opponent has just given
    Blunder
};
constexpr int kGradeCount = 11;

const char* gradeName(Grade g);
inline bool isError(Grade g) { return g >= Grade::Inaccuracy; }

// who the words are addressed to. During a game the coach talks to the player
// ("your knight", "my rook"); a review speaks of White and Black.
struct Voice {
    std::optional<Color> coach;  // the side the coach plays, if it talks to the player

    std::string possessive(Color owner) const;  // "my ", "your " or "White's "
    std::string subject(Color side) const;      // "I", "you" or "White"
    std::string object(Color side) const;       // "me", "you" or "White"
    std::string doing(Color side) const;        // "I'm ", "You're " or "White is "
};

// what a move achieves.
struct Idea {
    enum class Kind {
        Mate, Promotion, WinsMaterial, Fork, Recapture, Check, Attack, Escape, Defend, Castle,
        Develop, Trade, Centre, OpenFile, PassedPawn, ActiveKing, Sacrifice
    };
    Kind kind;
    std::string phrase;  // e.g. "attacking my rook on d8"
};

struct Review {
    Grade grade = Grade::Good;
    std::string comment;     // what the move does, or what is wrong with it
    std::string correction;  // the better move and its point; may be empty
    int score = 0;           // the position after the move, for the player
    double winLoss = 0;      // winning chance given away, 0..1
};

struct Hint {
    std::string idea;   // a nudge, without naming a piece
    std::string piece;  // which piece to move
    std::string move;   // the full answer
    Move best;
};

class Coach {
public:
    // finds the best move for the side to move.
    SearchResult study(const Board& board, const std::atomic<bool>& stop);
    //the same, and makes sure that the best line is several moves long.
    SearchResult studyLine(const Board& board, const std::atomic<bool>& stop);

    // time per search, in milliseconds. A whole-game review uses less.
    void setPace(int milliseconds) { pace_ = milliseconds; }

    // judges a move. `known` is an earlier study of `before`. `opportunity` tells
    // whether the opponent's last move was a mistake that could be punished.
    Review review(const Board& before, const Move& move, const std::optional<SearchResult>& known,
                  bool opportunity, Voice voice, const std::atomic<bool>& stop);

    // says what the coach's own move is for, and warns of what it threatens.
    std::string explainOwnMove(const Board& before, const Move& move) const;

    static Hint hint(const Board& board, const SearchResult& study);

    // the chance to win (0..1) that a score stands for. A pawn matters a lot in
    // an equal position and little in a decided one; this captures that.
    static double winChance(int score);
    // 0..100, from the winning chance a move gave away.
    static double accuracy(double winLoss);

private:
    std::string whatWentWrong(const Board& before, const Move& move, const SearchResult& best,
                              const SearchResult& reply, int scoreAfter, Grade grade,
                              Voice voice) const;
    bool isSacrifice(const Board& before, const Move& move) const;
    int secondBest(const Board& board, const SearchResult& best, const std::atomic<bool>& stop);

    Search search_;
    OpeningBook book_;
    int pace_ = 900;
};

// all ideas behind a legal move, most important first.
std::vector<Idea> findIdeas(Board board, const Move& move, Voice voice);

// material the side to move wins by starting an exchange on this square, in
// centipawns, if both sides capture sensibly. 0 if capturing does not pay.
int exchangeGain(Board& board, int square);

}  // namespace chess
