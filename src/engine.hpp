#pragma once

#include "config.hpp"
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>
#include <windows.h>

inline std::mutex g_startMutex;

class Engine {
    HANDLE in = nullptr, out = nullptr;
    PROCESS_INFORMATION pi{};
    std::string buffer;

    bool readChunk() {
        char tmp[4096];
        DWORD n = 0;
        if (!ReadFile(out, tmp, sizeof(tmp), &n, nullptr) || n == 0) return false;
        buffer.append(tmp, n);
        return true;
    }

public:
    Engine() {
        std::lock_guard<std::mutex> lock(g_startMutex);
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        HANDLE childIn = nullptr, childOut = nullptr;

        if (!CreatePipe(&childIn, &in, &sa, 0) || !CreatePipe(&out, &childOut, &sa, 0))
            throw std::runtime_error("Failed to create pipes");

        SetHandleInformation(in, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(out, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOA si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = childIn;
        si.hStdOutput = si.hStdError = childOut;

        std::string cmd = Config::ENGINE_PATH;
        BOOL ok = CreateProcessA(nullptr, &cmd[0], nullptr, nullptr, TRUE,
                                 CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
        CloseHandle(childIn);
        CloseHandle(childOut);

        if (!ok) throw std::runtime_error("Failed to open " + Config::ENGINE_PATH);
    }

    Engine(const Engine&) = delete;

    ~Engine() {
        try { send("quit"); } catch (...) {}
        if (WaitForSingleObject(pi.hProcess, 1000) != WAIT_OBJECT_0)
            TerminateProcess(pi.hProcess, 0);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        CloseHandle(in);
        CloseHandle(out);
    }

    void send(const std::string& cmd) {
        std::string msg = cmd + "\n";
        DWORD n = 0;
        if (!WriteFile(in, msg.data(), static_cast<DWORD>(msg.size()), &n, nullptr) || n != msg.size())
            throw std::runtime_error("Engine stopped responding");
    }

    std::vector<std::string> readUntil(const std::string& prefix) {
        std::vector<std::string> lines;
        while (true) {
            size_t eol;
            while ((eol = buffer.find('\n')) == std::string::npos) {
                if (!readChunk()) throw std::runtime_error("Engine closed unexpectedly");
            }
            std::string line = buffer.substr(0, eol);
            buffer.erase(0, eol + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            lines.push_back(line);
            if (line.rfind(prefix, 0) == 0) return lines;
        }
    }

    std::vector<std::string> command(const std::string& cmd) {
        send(cmd);
        send("isready");
        return readUntil("readyok");
    }

    int legalMoves() {
        send("go perft 1");
        std::string last = readUntil("Nodes searched").back();
        return std::stoi(last.substr(last.find(':') + 1));
    }

    void setup(const std::string& variant) {
        send("uci");
        readUntil("uciok");
        command("setoption name VariantPath value " + Config::INI_PATH);
        command("setoption name UCI_Variant value " + variant);
        command("setoption name Threads value 1");
        command("setoption name Hash value 64");
        command("setoption name Use NNUE value false");

        // Empirical verification of the loaded rules
        command("position fen k7/8/4P3/8/8/8/8/K7 w - - 0 1");
        int sixth = legalMoves();
        command("position fen k7/8/8/8/4P3/8/8/K7 w - - 0 1");
        int fourth = legalMoves();

        int wantSixth  = (variant == "classic_ctrl") ? 4 : 8;
        int wantFourth = (variant == "torpedo_ctrl") ? 5 : 4;
        if (sixth != wantSixth || fourth != wantFourth)
            throw std::runtime_error("Variant " + variant + " did not load properly");
    }
};
