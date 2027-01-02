#include <fstream>
#include <iostream>
#include <string>
#include "chess.hpp"

using namespace chess;

class FenVisitor : public pgn::Visitor {
public:
    std::ofstream& out;
    Board board;
    int count = 0;
    bool hasMoves = false;

    FenVisitor(std::ofstream& o) : out(o) {}

    void startPgn() override {
        board.setFen(constants::STARTPOS);
        hasMoves = false;
    }

    void header(std::string_view key, std::string_view value) override {}

    void startMoves() override {}

    void move(std::string_view move, std::string_view comment) override {
        board.makeMove(uci::parseSan(board, move));
        hasMoves = true;
    }

    void endPgn() override {
        if (hasMoves) {
            out << board.getFen() << "\n";
            count++;
            hasMoves = false;
        }
    }
};

int main() {
    const std::string inputPath  = "../books/8moves_v3.pgn";
    const std::string outputPath = "../books/8moves_v3.fen";

    std::ifstream in(inputPath, std::ios::binary);
    if (!in.is_open()) {
        std::cerr << "Error opening the file" << inputPath << "\n";
        return 1;
    }

    std::ofstream out(outputPath);
    if (!out.is_open()) {
        std::cerr << "Error creating the file" << outputPath << "\n";
        return 1;
    }

    FenVisitor visitor(out);
    pgn::StreamParser parser(in);
    parser.readGames(visitor);

    visitor.endPgn();

    std::cout << "Conversion completed" << visitor.count << " games saved to " << outputPath << "\n";
    return 0;
}
