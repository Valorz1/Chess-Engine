#include "GameReview.h"

#include <algorithm>
#include <memory>
#include <thread>

namespace chess {

namespace {

// Runs job(worker, i) for every i below `count`, several at a time. Each worker
// takes the next free number, so a slow position does not hold up the others.
template <typename Job>
void forEachParallel(std::size_t count, std::size_t workers, const std::atomic<bool>& stop, Job job) {
    std::atomic<std::size_t> next{0};
    std::vector<std::thread> threads;
    for (std::size_t w = 0; w < workers; ++w) {
        threads.emplace_back([&, w] {
            for (std::size_t i = next++; i < count && !stop; i = next++) job(w, i);
        });
    }
    for (std::thread& t : threads) t.join();
}

// The value of a position in which the game is over.
SearchResult finalResult(const Board& board) {
    SearchResult r;
    r.score = board.inCheck() ? -Search::kMate : 0;
    return r;
}

// Between the plain average, which hides single blunders, and the harmonic
// average, which punishes them hard.
double overallAccuracy(const std::vector<double>& values) {
    if (values.empty()) return 0;
    double sum = 0, inverse = 0;
    for (double v : values) {
        sum += v;
        inverse += 1 / std::max(v, 5.0);
    }
    const double n = static_cast<double>(values.size());
    return (sum / n + n / inverse) / 2;
}

}  // namespace

std::vector<Board> positionsOf(Board current) {
    std::vector<Board> positions{current};
    while (!current.lastMove().isNone()) {
        current.undoMove();
        positions.push_back(current);
    }
    std::reverse(positions.begin(), positions.end());
    return positions;
}

GameReport reviewGame(const std::vector<Board>& positions, const std::vector<Move>& moves,
                      const std::atomic<bool>& stop, std::atomic<float>& progress) {
    GameReport report;
    report.studies.resize(positions.size());
    report.moves.resize(moves.size());

    // Leave one processor core free for the window.
    const std::size_t cores = std::max(2u, std::thread::hardware_concurrency());
    const std::size_t workers = std::min<std::size_t>({cores - 1, 6, std::max<std::size_t>(1, moves.size())});
    std::vector<std::unique_ptr<Coach>> coaches;
    for (std::size_t i = 0; i < workers; ++i) {
        coaches.push_back(std::make_unique<Coach>());
        coaches.back()->setPace(350);
    }
    std::atomic<std::size_t> done{0};
    const float total = static_cast<float>(positions.size() + moves.size());
    const auto advance = [&] { progress = static_cast<float>(++done) / total; };

    // First find the best move everywhere, then compare with what was played.
    forEachParallel(positions.size(), workers, stop, [&](std::size_t w, std::size_t i) {
        Board board = positions[i];
        report.studies[i] = board.hasLegalMove() ? coaches[w]->study(board, stop) : finalResult(board);
        advance();
    });
    forEachParallel(moves.size(), workers, stop, [&](std::size_t w, std::size_t i) {
        // The mover's chances rose by as much as the opponent's last move lost.
        const bool opportunity =
            i > 0 && Coach::winChance(report.studies[i].score) -
                             Coach::winChance(-report.studies[i - 1].score) >= 0.10;
        report.moves[i] =
            coaches[w]->review(positions[i], moves[i], report.studies[i], opportunity, Voice{}, stop);
        advance();
    });
    if (stop) return report;

    std::array<std::vector<double>, 2> accuracies;
    for (std::size_t i = 0; i < positions.size(); ++i) {
        const Color side = positions[i].sideToMove();
        const int score = report.studies[i].score;
        report.whiteScores.push_back(side == Color::White ? score : -score);
        if (i == moves.size()) break;
        ++report.counts[index(side)][static_cast<int>(report.moves[i].grade)];
        accuracies[index(side)].push_back(Coach::accuracy(report.moves[i].winLoss));
    }
    for (int c = 0; c < 2; ++c) report.accuracy[c] = overallAccuracy(accuracies[c]);
    return report;
}

}  // namespace chess
