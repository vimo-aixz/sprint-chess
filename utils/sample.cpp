#include <algorithm>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

int main() {
    const std::string inputPath  = "books/8moves_v3.fen";
    const std::string outputPath = "books/sample.fen";
    const size_t SAMPLE_SIZE     = 4400;
    const unsigned int SEED      = 42;

    std::ifstream in(inputPath);
    if (!in.is_open()) {
        std::cerr << "Error: Cannot open " << inputPath << " (run from repository root)\n";
        return 1;
    }

    std::vector<std::string> fens;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) fens.push_back(line);
    }

    if (fens.size() < SAMPLE_SIZE) {
        std::cerr << "Error: Book only has " << fens.size() << " lines.\n";
        return 1;
    }

    std::mt19937 rng(SEED);
    std::shuffle(fens.begin(), fens.end(), rng);

    std::ofstream out(outputPath);
    if (!out.is_open()) {
        std::cerr << "Error: Cannot create " << outputPath << "\n";
        return 1;
    }

    for (size_t i = 0; i < SAMPLE_SIZE; ++i) {
        out << fens[i] << "\n";
    }

    std::cout << "Successfully sampled " << SAMPLE_SIZE << " openings (seed=" << SEED
              << ") into " << outputPath << "\n";
    return 0;
}
