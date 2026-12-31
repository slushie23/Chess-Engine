// The ways the program can run; main.cpp picks one from the command line.
#ifndef MODES_H
#define MODES_H

void runUCI();            // Uci.cpp
void runInteractive();    // Interactive.cpp
bool runPerftSuite();     // Bench.cpp; true if every position matches
void runBench(int depth); // Bench.cpp

#endif
