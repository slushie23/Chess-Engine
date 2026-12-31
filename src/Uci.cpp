#include "../include/Board.h"
#include "../include/Modes.h"
#include <algorithm>
#include <iostream>
#include <sstream>
#include <string>

using namespace std;

// ── UCI protocol loop (for Arena / Cute Chess / Lichess) ─────────────────────

void runUCI() {
    Board board;
    string line;

    while (getline(cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        if (line == "uci") {
            cout << "id name ChessEngine\n"
                 << "id author Yuvraj Sahota\n"
                 << "uciok\n";
            cout.flush();
        }
        else if (line == "isready") {
            cout << "readyok\n";
            cout.flush();
        }
        else if (line == "ucinewgame") {
            board.clearSearchState();
            board.resetToStart();
        }
        else if (line.rfind("position", 0) == 0) {
            string rest = line.size() > 9 ? line.substr(9) : "";
            string posPart = rest, movesPart = "";
            size_t mi = rest.find(" moves");
            if (mi != string::npos) {
                posPart   = rest.substr(0, mi);
                movesPart = rest.size() > mi + 7 ? rest.substr(mi + 7) : "";
            }

            if (posPart == "startpos") {
                board.resetToStart();
            } else if (posPart.rfind("fen ", 0) == 0) {
                board.setFromFen(posPart.substr(4));
            }

            if (!movesPart.empty()) {
                istringstream iss(movesPart);
                string uci;
                while (iss >> uci) {
                    Move m = board.parseUciMove(uci);
                    board.makeMove(m);
                    board.whiteTurn = !board.whiteTurn;
                }
            }
        }
        else if (line.rfind("go", 0) == 0) {
            int depth = 6, timeLimitMs = 0;
            int wtime = 0, btime = 0, winc = 0, binc = 0, movestogo = 0;

            // substr(2) safely skips "go" and leaves the space+args for >> parsing
            istringstream iss(line.size() > 2 ? line.substr(2) : "");
            string token;
            while (iss >> token) {
                if      (token == "depth")     iss >> depth;
                else if (token == "movetime")  { iss >> timeLimitMs; depth = 100; }
                else if (token == "wtime")     iss >> wtime;
                else if (token == "btime")     iss >> btime;
                else if (token == "winc")      iss >> winc;
                else if (token == "binc")      iss >> binc;
                else if (token == "movestogo") iss >> movestogo;
                else if (token == "infinite")  { depth = 7; timeLimitMs = 0; }
            }

            if (wtime > 0 || btime > 0) {
                int myTime = board.whiteTurn ? wtime : btime;
                int myInc  = board.whiteTurn ? winc  : binc;
                // Use movestogo when provided; otherwise assume ~25 moves remaining
                int divisor = (movestogo > 0) ? movestogo + 2 : 25;
                timeLimitMs = myTime / divisor + myInc / 2;
                // A big increment must not budget more than is left on the clock
                timeLimitMs = max(10, min(timeLimitMs, myTime / 2));
                depth = 100;
            }

            Move best = board.getBestMoveTime(depth, timeLimitMs);
            cout << "bestmove " << (best.fromR < 0 ? "0000" : board.moveToUci(best)) << "\n";
            cout.flush();
        }
        else if (line == "stop") {
            // Single-threaded: search already finished and bestmove already sent.
            // Nothing to do, but we must not crash on this command.
        }
        else if (line == "quit") {
            break;
        }
    }
}
