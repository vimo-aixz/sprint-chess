#include "config.hpp"
#include "game.hpp"
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
std::mutex g_printMutex;

std::set<int> loadCompleted(const std::string& variant) {
    std::set<int> done;
    if (!fs::exists(Config::RESULTS_DIR)) return done;

    for (const auto& entry : fs::directory_iterator(Config::RESULTS_DIR)) {
        std::string name = entry.path().filename().string();
        if (name.rfind(variant + "_t", 0) != 0 || entry.path().extension() != ".csv") continue;

        std::ifstream file(entry.path());
        std::string line;
        while (std::getline(file, line)) {
            if (line.size() < 3 || line.compare(line.size() - 3, 3, ",ok") != 0) continue;
            std::istringstream is(line);
            std::string v, id;
            if (std::getline(is, v, ',') && std::getline(is, id, ',') && v == variant)
                done.insert(std::stoi(id));
        }
    }
    return done;
}

std::ofstream openAppendSafe(const std::string& path) {
    bool needsNewline = false;
    {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (f && f.tellg() > 0) {
            f.seekg(-1, std::ios::end);
            needsNewline = (f.get() != '\n');
        }
    }
    std::ofstream out(path, std::ios::app);
    if (!out) throw std::runtime_error("Failed to open file for writing: " + path);
    if (needsNewline) out << "\n";
    return out;
}

void worker(int t, const std::string& variant, const std::vector<std::string>& book,
            const std::vector<int>& pending, std::atomic<size_t>& next,
            std::atomic<int>& finished, std::atomic<bool>& failed) {
    try {
        Engine white, black;
        white.setup(variant);
        black.setup(variant);

        std::string base = Config::RESULTS_DIR + "/" + variant + "_t" + std::to_string(t);
        bool isNew = !fs::exists(base + ".csv");
        std::ofstream csv = openAppendSafe(base + ".csv");
        std::ofstream pgn = openAppendSafe(base + ".pgn");

        if (isNew) {
            csv << "variant,opening_id,result,reason,ply,sixth_uses,first_sixth_ply,"
                   "earlier_uses,ply_with_sixth_available,ms,status\n";
        }

        size_t i;
        while (!failed && (i = next++) < pending.size()) {
            int id = pending[i];
            GameResult g = playGame(white, black, book[id]);

            pgn << "[Event \"Sixth Gear Chess\"]\n"
                << "[Variant \"" << variant << "\"]\n"
                << "[Round \"" << id << "\"]\n"
                << "[SetUp \"1\"]\n"
                << "[FEN \"" << book[id] << "\"]\n"
                << "[Result \"" << g.result << "\"]\n"
                << "[Termination \"" << g.reason << "\"]\n"
                << "[Nodes \"" << Config::NODES << "\"]\n\n"
                << g.pgnMoves << g.result << "\n\n" << std::flush;

            csv << variant << ',' << id << ',' << g.result << ',' << g.reason << ',' << g.ply << ','
                << g.sixthUses << ',' << g.sixthFirst << ',' << g.earlierUses << ','
                << g.sixthAvail << ',' << g.ms << ",ok\n" << std::flush;

            int n = ++finished;
            std::lock_guard<std::mutex> lock(g_printMutex);
            std::cout << "\r" << variant << ": " << n << "/" << pending.size() << std::flush;
        }
    } catch (const std::exception& ex) {
        failed = true;
        std::lock_guard<std::mutex> lock(g_printMutex);
        std::cerr << "\nERROR (thread " << t << "): " << ex.what() << "\n";
    }
}

int main(int argc, char** argv) {
    std::string variant = (argc > 1) ? argv[1] : "";
    if (variant != "classic_ctrl" && variant != "torpedo_ctrl" && variant != "sprint_chess") {
        std::cout << "Usage: arbitro <classic_ctrl|torpedo_ctrl|sprint_chess> [openings_limit]\n";
        return 1;
    }


    for (const auto& path : {Config::ENGINE_PATH, Config::INI_PATH, Config::BOOK_PATH}) {
        if (!fs::exists(path)) {
            std::cerr << "Cannot find " << path << " (run from repository root)\n";
            return 1;
        }
    }

    std::vector<std::string> book;
    std::ifstream file(Config::BOOK_PATH);
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) book.push_back(line);
    }

    int limit = (argc > 2) ? std::min<int>(std::stoi(argv[2]), static_cast<int>(book.size()))
                           : static_cast<int>(book.size());

    fs::create_directories(Config::RESULTS_DIR);
    std::set<int> done = loadCompleted(variant);
    std::vector<int> pending;
    for (int id = 0; id < limit; ++id) {
        if (!done.count(id)) pending.push_back(id);
    }

    std::cout << variant << ": " << pending.size() << " games pending\n";

    std::atomic<size_t> next{0};
    std::atomic<int> finished{0};
    std::atomic<bool> failed{false};
    std::vector<std::thread> threads;

    for (int t = 0; t < Config::THREADS; ++t) {
        threads.emplace_back(worker, t, std::cref(variant), std::cref(book), std::cref(pending),
                             std::ref(next), std::ref(finished), std::ref(failed));
    }
    for (auto& th : threads) th.join();

    std::cout << "\n";
    return failed ? 1 : 0;
}
