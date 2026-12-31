#include "../include/Board.h"
#include "../include/Modes.h"
#include <cctype>
#include <iostream>
#include <string>
#include <vector>

using namespace std;

// ── Interactive human-vs-engine game ─────────────────────────────────────────

void runInteractive() {
    Board board;

    while (true) {
        board.printBoard();
        cout << "Evaluation: " << board.evaluate() << "\n";

        // Human (White)
        vector<Move> whiteMoves = board.generateAllMoves(true);
        if (whiteMoves.empty()) {
            cout << (board.isInCheck(true) ? "Checkmate! Black wins." : "Stalemate!") << "\n";
            break;
        }

        cout << "White to move (e2 e4) or '9' to quit: ";
        string input;
        if (!getline(cin, input)) break;
        if (input == "9") break;

        if (input.size() < 5 || input[2] != ' ') {
            cout << "Invalid input format. Use: e2 e4\n";
            continue;
        }

        char fc = input[0], fr = input[1], tc = input[3], tr = input[4];
        if (fc < 'a' || fc > 'h' || tc < 'a' || tc > 'h' ||
            fr < '1' || fr > '8' || tr < '1' || tr > '8') {
            cout << "Invalid coordinates. Columns a-h, rows 1-8.\n";
            continue;
        }

        int fromC = fc - 'a', fromR = 8 - (fr - '0');
        int toC   = tc - 'a', toR   = 8 - (tr - '0');

        bool found = false;
        for (const Move& m : whiteMoves)
            if (m.fromR == fromR && m.fromC == fromC && m.toR == toR && m.toC == toC)
                { found = true; break; }

        if (!found) { cout << "Invalid move!\n"; continue; }

        board.movePiece(fromR, fromC, toR, toC);
        board.whiteTurn = false;

        // Engine (Black)
        board.printBoard();
        cout << "Evaluation: " << board.evaluate() << "\n";

        vector<Move> blackMoves = board.generateAllMoves(false);
        if (blackMoves.empty()) {
            cout << (board.isInCheck(false) ? "Checkmate! White wins." : "Stalemate!") << "\n";
            break;
        }

        cout << "Black (engine) is thinking...\n";
        Move engineMove = board.getBestMoveTime(6, 0, false);
        cout << "Black plays: "
             << char('a' + engineMove.fromC) << (8 - engineMove.fromR) << " to "
             << char('a' + engineMove.toC)   << (8 - engineMove.toR);
        if (engineMove.promotion != '.') cout << "=" << (char)tolower(engineMove.promotion);
        cout << "\n";
        // Use makeMove directly so the engine's exact promotion choice is respected
        board.makeMove(engineMove);
        board.whiteTurn = true;
    }
}
