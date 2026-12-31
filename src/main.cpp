#include "../include/Modes.h"
#include <iostream>
#include <string>

using namespace std;

// ── Entry point ───────────────────────────────────────────────────────────────
//
//   chess.exe          →  UCI mode  (for Arena / any GUI)
//   chess.exe --play   →  interactive terminal game
//   chess.exe --perft  →  move generation correctness suite
//   chess.exe --bench [depth]  →  fixed-depth search timing

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--play") {
            runInteractive();
            return 0;
        }
        if (arg == "--perft") {
            return runPerftSuite() ? 0 : 1;
        }
        if (arg == "--bench") {
            runBench(i + 1 < argc ? stoi(argv[i + 1]) : 6);
            return 0;
        }
    }

    // Leave cout synced with stdio: the UCI and search threads both write to it
    cin.tie(nullptr);
    runUCI();
    return 0;
}
