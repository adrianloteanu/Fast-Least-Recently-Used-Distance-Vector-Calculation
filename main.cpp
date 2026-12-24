#include "ldv_analysis.h"

int main()
{
    LDVAnalysis ldv;

    // Simple artificial memory trace
    uint64_t trace[] = {1, 2, 3, 1, 1, 4, 5, 2, 1};

    for (uint64_t address : trace) {
        ldv.do_transaction(address);
    }

    // Expected logarithmic histogram
    vector<uint64_t> expected(_DISTANCE_BINS, 0);

    expected[0]  = 1; // Distance 1
    expected[1]  = 1; // Distances 2-3
    expected[2]  = 2; // Distances 4-7
    expected[31] = 5; // Cold references (infinity)

    vector<uint64_t> actual = ldv.getDistanceVector();

    if (actual == expected) {
        cout << "TEST PASSED" << endl;
    }
    else {
        cout << "TEST FAILED" << endl;

        for (int i = 0; i < _DISTANCE_BINS; i++) {
            if (actual[i] != expected[i]) {
                cout << "Bin " << i
                     << ": expected " << expected[i]
                     << ", got " << actual[i] << endl;
            }
        }

        return 1;
    }

    ldv.print_stats(0);

    return 0;
}