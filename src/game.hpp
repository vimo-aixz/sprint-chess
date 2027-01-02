#pragma once

#include "config.hpp"
#include "engine.hpp"
#include "rules.hpp"
#include <chrono>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>

struct GameResult {
    std::string result, reason, pgnMoves;
    int ply = 0, sixthUses = 0, sixthFirst = 0, earlierUses = 0, sixthAvail = 0, ms = 0;
};

inline GameResult playGame(Engine& white, Engine& black, const std::string& startFen) {
    GameResult g;
    auto t0 = std::chrono::steady_clock::now();

    white.command("ucinewgame");
    black.command("ucinewgame");

    std::string basePos = "position fen " + startFen;
    std::string played;
    std::map<std::string, int> seen;
    std::ostringstream text;

    while (true) {
        std::string cmd = basePos + (played.empty() ? "" : " moves" + played);
        white.command(cmd);
        Position p = inspect(white);
        int repetitions = ++seen[p.key];

        if (white.legalMoves() == 0) {
            g.result = p.check ? (p.white ? "0-1" : "1-0") : "1/2-1/2";
            g.reason = p.check ? "checkmate" : "stalemate";
            break;
        }
        if (insufficientMaterial(p))      g.reason = "insufficient_material";
        else if (repetitions >= 3)        g.reason = "repetition";
        else if (p.halfmove >= 100)       g.reason = "fifty_move_rule";
        else if (g.ply >= Config::MAX_PLY) g.reason = "max_ply";

        if (!g.reason.empty()) {
            g.result = "1/2-1/2";
            break;
        }

        bool available = sixthAvailable(p);
        g.sixthAvail += available;

        Engine& mover = p.white ? white : black;
        if (!p.white) mover.command(cmd);
        mover.send("go nodes " + std::to_string(Config::NODES));

        std::string score = "?", depth = "?", best;
        for (const std::string& line : mover.readUntil("bestmove")) {
            std::istringstream is(line);
            std::string word;
            is >> word;
            if (word == "bestmove") {
                is >> best;
                break;
            }
            if (word != "info") continue;
            while (is >> word) {
                if (word == "depth") is >> depth;
                else if (word == "score") {
                    std::string kind, val;
                    is >> kind >> val;
                    score = kind + " " + val;
                } else if (word == "pv") break;
            }
        }

        if (best.size() < 4 || best[0] < 'a' || best[0] > 'h')
            throw std::runtime_error("Unexpected bestmove '" + best + "' at " + p.fen);

        int special = classifyMove(p, best);
        if (special == 6) {
            ++g.sixthUses;
            if (!g.sixthFirst) g.sixthFirst = g.ply + 1;
        } else if (special == 1) {
            ++g.earlierUses;
        }

        played += " " + best;
        ++g.ply;
        text << best << " {" << score << " d" << depth << (available ? " D" : "") << "} ";
        if (g.ply % 6 == 0) text << "\n";
    }

    g.pgnMoves = text.str();
    g.ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::steady_clock::now() - t0).count());
    return g;
}
