#pragma once

#include "engine.hpp"
#include <cctype>
#include <sstream>
#include <stdexcept>
#include <string>

struct Position {
    std::string fen, key;
    char board[8][8]{};
    bool white = true, check = false;
    int halfmove = 0;
};

inline Position inspect(Engine& e) {
    Position p;
    for (const std::string& l : e.command("d")) {
        if (l.rfind("Fen: ", 0) == 0) p.fen = l.substr(5);
        if (l.rfind("Checkers:", 0) == 0)
            p.check = l.find_first_not_of(" \t", 9) != std::string::npos;
    }

    std::istringstream is(p.fen);
    std::string b, turn, castle, ep;
    if (!(is >> b >> turn >> castle >> ep >> p.halfmove))
        throw std::runtime_error("FEN ilegible: " + p.fen);

    p.white = (turn == "w");
    p.key = b + " " + turn + " " + castle + " " + ep;

    for (auto& row : p.board)
        for (char& c : row) c = '.';

    int r = 7, f = 0;
    for (char c : b) {
        if (c == '/') { --r; f = 0; }
        else if (std::isdigit(static_cast<unsigned char>(c))) f += c - '0';
        else p.board[r][f++] = c;
    }
    return p;
}

inline bool insufficientMaterial(const Position& p) {
    int knights = 0, bishops[2] = {0, 0};
    for (int r = 0; r < 8; ++r) {
        for (int f = 0; f < 8; ++f) {
            char c = static_cast<char>(std::tolower(static_cast<unsigned char>(p.board[r][f])));
            if (c == 'p' || c == 'r' || c == 'q') return false;
            if (c == 'n') ++knights;
            if (c == 'b') ++bishops[(r + f) % 2];
        }
    }
    int minors = knights + bishops[0] + bishops[1];
    return minors <= 1 || (knights == 0 && (bishops[0] == 0 || bishops[1] == 0));
}

inline bool sixthAvailable(const Position& p) {
    int r = p.white ? 5 : 2;
    int dir = p.white ? 1 : -1;
    char pawn = p.white ? 'P' : 'p';
    for (int f = 0; f < 8; ++f) {
        if (p.board[r][f] == pawn && p.board[r + dir][f] == '.' && p.board[r + 2 * dir][f] == '.')
            return true;
    }
    return false;
}

// 0 = normal, 6 = double from sixth rank, 1 = double from rows 3..5 (Torpedo)
inline int classifyMove(const Position& p, const std::string& m) {
    int f = m[0] - 'a', from = m[1] - '1', to = m[3] - '1';
    if (std::toupper(static_cast<unsigned char>(p.board[from][f])) != 'P') return 0;
    if (std::abs(to - from) != 2) return 0;
    int relative = p.white ? from + 1 : 8 - from;
    if (relative == 6) return 6;
    return (relative > 2) ? 1 : 0;
}
