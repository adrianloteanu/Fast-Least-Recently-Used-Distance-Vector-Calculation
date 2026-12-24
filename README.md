Made by Adrian Loteanu sometime in 2013

Fast-Least-Recently-Used-Distance-Vector-Calculation
Algorithm that calculates the Least Recently Used Distances for an array of numbers 
(usually memory addresses) in O(NLogN) time complexity optimized for ILP on modern CPUs. 
Similar in concept to the Bennett Kruskal algorithm but optimized for high IPC and made to
 work for initially unknown trace sizes (streaming data from an emulator).


Compile with : 
clang++ main.cpp ldv_realoc.cpp -o ldv
or
g++ -std=c++14 -O3 main.cpp ldv_realoc.cpp -o ldv_test

Alternatively use the makefile
Compile:
make
Remove compiled binary:
make clean

Run a test with ./ldv

The relevant code is in ldv_realloc.cpp which defines the LDV analysis class.
The simplest way to use it is as such: 

Define an LDV analysis object
LDVAnalysis ldv;

Simple artificial memory trace
uint64_t trace[] = {1, 2, 3, 1, 1, 4, 5, 2, 1};

for (uint64_t address : trace) {
    ldv.do_transaction(address);
}_

At the end retrieve the result:
vector<uint64_t> actual = ldv.getDistanceVector();
