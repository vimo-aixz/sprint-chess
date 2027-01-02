#include "chess.hpp"
#include "config.hpp"
#include "engine.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

struct EvalScore {
    std::string type;
    int value = 0;
};

struct CandidatePos {
    int openingId = -1;
    int ply = 0;
    std::string fen;
    std::string playedMove;
};

// Extracts positions from PGN files where a pawn has the option to move two squares from the sixth rank.
class SixthPosExtractor : public chess::pgn::Visitor {
public:
    std::vector<CandidatePos>& outList;
    chess::Board board;
    int currentOpeningId = -1;
    int currentPly = 0;

    SixthPosExtractor(std::vector<CandidatePos>& list) : outList(list) {}

    void startPgn() override {
        currentOpeningId = -1;
        currentPly = 0;
    }

    void header(std::string_view key, std::string_view value) override {
        if (key == "Round") {
            currentOpeningId = std::stoi(std::string(value));
        } else if (key == "FEN") {
            board.setFen(value);
        }
    }

    void startMoves() override {}

    void move(std::string_view moveStr, std::string_view comment) override {
        // Si el comentario tiene la etiqueta 'D', guardamos el FEN ANTES de ejecutar la jugada
        if (comment.find(" D") != std::string_view::npos) {
            outList.push_back({currentOpeningId, currentPly + 1, board.getFen(), std::string(moveStr)});
        }
        board.makeMove(chess::uci::uciToMove(board, moveStr));
        currentPly++;
    }

    void endPgn() override {}
};

EvalScore evaluateFen(Engine& engine, const std::string& fen, int nodes) {
    engine.command("ucinewgame");
    engine.command("position fen " + fen);
    engine.send("go nodes " + std::to_string(nodes));

    EvalScore res{"cp", 0};
    for (const std::string& line : engine.readUntil("bestmove")) {
        std::istringstream is(line);
        std::string word;
        is >> word;
        if (word == "bestmove") break;
        if (word != "info") continue;

        while (is >> word) {
            if (word == "score") {
                is >> res.type >> res.value;
            } else if (word == "pv") {
                break;
            }
        }
    }
    return res;
}

int main() {
    if (!fs::exists(Config::RESULTS_DIR)) {
        std::cerr << "Error: Cannot find directory " << Config::RESULTS_DIR << "\n";
        return 1;
    }

    std::vector<CandidatePos> candidates;
    SixthPosExtractor extractor(candidates);

    std::cout << "Scanning classic_ctrl PGN files for 'D' positions...\n";
    for (const auto& entry : fs::directory_iterator(Config::RESULTS_DIR)) {
        std::string name = entry.path().filename().string();
        if (name.rfind("classic_ctrl_t", 0) == 0 && entry.path().extension() == ".pgn") {
            std::ifstream in(entry.path(), std::ios::binary);
            chess::pgn::StreamParser parser(in);
            parser.readGames(extractor);
        }
    }

    std::cout << "Found " << candidates.size() << " positions with 6th-rank double-step available.\n";
    if (candidates.empty()) return 0;

    // Inicializamos ambos motores bajo exactamente los mismos parametros
    Engine classicEngine, sprintEngine;
    classicEngine.setup("classic_ctrl");
    sprintEngine.setup("sprint_chess");

    std::string outCsv = Config::RESULTS_DIR + "/sixth_rank_eval_diff.csv";
    std::ofstream csv(outCsv);
    csv << "opening_id,ply,turn,classic_move,classic_type,classic_val,sprint_type,sprint_val,cp_diff,fen\n";

    for (size_t i = 0; i < candidates.size(); ++i) {
        const auto& c = candidates[i];
        EvalScore scClassic = evaluateFen(classicEngine, c.fen, Config::NODES);
        EvalScore scSprint  = evaluateFen(sprintEngine,  c.fen, Config::NODES);

        std::istringstream iss(c.fen);
        std::string b, turn;
        iss >> b >> turn;

        // Delta as centipawns
        std::string diffStr = "NA";
        if (scClassic.type == "cp" && scSprint.type == "cp") {
            diffStr = std::to_string(scSprint.value - scClassic.value);
        }

        csv << c.openingId << "," << c.ply << "," << turn << "," << c.playedMove << ","
            << scClassic.type << "," << scClassic.value << ","
            << scSprint.type << "," << scSprint.value << ","
            << diffStr << ",\"" << c.fen << "\"\n";

        if ((i + 1) % 50 == 0 || (i + 1) == candidates.size()) {
            std::cout << "\rEvaluated: " << (i + 1) << "/" << candidates.size() << std::flush;
        }
    }

    std::cout << "\nDone! Results saved to " << outCsv << "\n";
    return 0;
}
