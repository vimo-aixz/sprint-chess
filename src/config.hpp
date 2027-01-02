#pragma once

#include <string>

namespace Config {
    const std::string ENGINE_PATH = "engine\\stockfish.exe";
    const std::string INI_PATH    = "variants\\variants.ini";
    const std::string BOOK_PATH   = "books\\sample.fen";
    const std::string RESULTS_DIR = "results";

    constexpr int THREADS = 7;
    constexpr int NODES   = 50000;
    constexpr int MAX_PLY = 1000;
}
