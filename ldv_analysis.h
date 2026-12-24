// Implementation of a fast "Least Recently Used Distance Vector" calculation - .h file
// Code written by Adrian Loteanu - adrianloteanu@yahoo.com
// Version 2.0

#ifndef _LDV_ANALYSIS_INCLUDED_
#define _LDV_ANALYSIS_INCLUDED_

#define _DEFAULT_TRACE_SIZE (1<<26) // enough for ~64 million references
#define _DISTANCE_BINS 32
#define UNSIGNED_INFINITY (1ULL<<31)
#define TRUE 1
#define FALSE 0

#include "utils.h"

using namespace std;

// class wrapper for the LDV calculation algorithm
class LDVAnalysis
{

private:
	uint64_t N; // current trace length, needed for allocating datastructure
	uint64_t addressesSoFar;
	uint64_t An_1,An_2; // store stack presence status of n-1th and n-2th addresses read
	vector<uint64_t> logArray; // used to store partial stack distances
	vector<uint64_t> distanceVector; // distance vector with power of 2 bins
	unordered_map<uint64_t, uint64_t> reference_map;

	/*DeBruijn style table for calculating logarithms*/
	const int conversion_table[64] = {  63,  0, 58,  1, 59, 47, 53,  2,
    					        60, 39, 48, 27, 54, 33, 42,  3,
    					        61, 51, 37, 40, 49, 18, 28, 20,
    					        55, 30, 34, 11, 43, 14, 22,  4,
    					        62, 57, 46, 52, 38, 26, 32, 41,
    				                   50, 36, 17, 19, 29, 10, 13, 21,
    					        56, 45, 25, 31, 35, 16,  9, 12,
    				                   44, 24, 15,  8, 23,  7,  6,  5 };
	void reallocate();

public:
	// Construction - Destruction
	LDVAnalysis();
	~LDVAnalysis();

	// Function that resets all the counters/statistics
	void reset();

	// Computes the integer logarithm base 2 of a 64 bit unsigned integer number
	uint64_t log2_64 (uint64_t value);

	uint64_t getCurrentInternalSize();

	vector<uint64_t> getInternalVector();

	vector<uint64_t> getDistanceVector();

	uint64_t getProcessedRefs();

	uint64_t calculateIntervalDistance(uint64_t a,uint64_t b);

	/*This function will remove the element on "position" from appropriate virtual stack
	* Parameters:
	*	@logArray - the array that stores how many stack elements are in each division of the reference array
	*	@position - the position in the reference array that we want to remove
	*	@N - Size of the virtual reference array (next power of 2 after the proper size)
	* Runs in O(log N) time and O(1) space
	*/
	void discountLogArray(uint64_t position);

	/*This function will add the element on "position" to appropriate virtual stack
	* Parameters:
	*	@logArray - the array that stores how many stack elements are in each division of the reference array
	*	@position - the position in the reference array that we want to remove
	*	@N - Size of the virtual reference array (next power of 2 after the proper size)
	* Runs in O(log N) time and O(1) space
	*/
	void updateLogArray(uint64_t position);

	// Function that process a phisical address of a transaction for LDV
	void do_transaction(uint64_t address);

	// Function that prints the LDV Analysis at STDOUT
	void print_stats(unsigned core_no);

	// Function that saves the LDV Analysis in a file (file_name)
	void write_stats(const char *file_name, unsigned core_no);
};

#endif // _LDV_ANALYSIS_INCLUDED_