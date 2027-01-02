#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

struct CsvRow {
    int openingId;
    std::string rawLine;
};

void mergeVariant(const std::string& variant, const std::string& resultsDir, int numThreads) {
    std::vector<CsvRow> rows;
    std::string header;

    // Collect CSV rows from each thread's file
    for (int t = 0; t < numThreads; ++t) {
        std::string path = resultsDir + "/" + variant + "_t" + std::to_string(t) + ".csv";
        std::ifstream file(path);
        if (!file.is_open()) continue;

        std::string line;
        if (std::getline(file, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (header.empty()) header = line;
        }

        while (std::getline(file, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.size() < 3 || line.compare(line.size() - 3, 3, ",ok") != 0) continue;

            std::istringstream is(line);
            std::string v, idStr;
            if (std::getline(is, v, ',') && std::getline(is, idStr, ',')) {
                try {
                    rows.push_back({std::stoi(idStr), line});
                } catch (...) {}
            }
        }
    }

    // Order by openingId and remove duplicates
    std::sort(rows.begin(), rows.end(), [](const CsvRow& a, const CsvRow& b) {
        return a.openingId < b.openingId;
    });
    rows.erase(std::unique(rows.begin(), rows.end(), [](const CsvRow& a, const CsvRow& b) {
        return a.openingId == b.openingId;
    }), rows.end());

    // Save merged CSV and PGN files
    std::string outCsvPath = resultsDir + "/" + variant + "_all.csv";
    std::ofstream outCsv(outCsvPath);
    if (!header.empty()) outCsv << header << "\n";
    for (const auto& r : rows) {
        outCsv << r.rawLine << "\n";
    }

    // Merge PGN files
    std::string outPgnPath = resultsDir + "/" + variant + "_all.pgn";
    std::ofstream outPgn(outPgnPath, std::ios::binary);
    int pgnFilesMerged = 0;

    for (int t = 0; t < numThreads; ++t) {
        std::string path = resultsDir + "/" + variant + "_t" + std::to_string(t) + ".pgn";
        std::ifstream inPgn(path, std::ios::binary);
        if (!inPgn.is_open()) continue;

        outPgn << inPgn.rdbuf();
        pgnFilesMerged++;
    }

    std::cout << "[" << variant << "] CSV merged: " << rows.size() << " games -> " << outCsvPath
              << " | PGN files merged: " << pgnFilesMerged << " -> " << outPgnPath << "\n";
}

int main() {
    const std::string resultsDir = "results";
    const int numThreads = 7;

    if (!fs::exists(resultsDir)) {
        std::cerr << "Error: Directory '" << resultsDir << "' not found (run from repository root).\n";
        return 1;
    }

    for (const std::string& variant : {"classic_ctrl", "torpedo_ctrl", "sprint_chess"}) {
        mergeVariant(variant, resultsDir, numThreads);
    }

    std::cout << "Merge completed successfully!\n";
    return 0;
}
