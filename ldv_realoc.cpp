// Implementation of a fast "Least Recently Used Distance Vector" calculation - .cpp file
// Code written by Adrian Loteanu - adrianloteanu@yahoo.com
// Version 2.0

#include "ldv_analysis.h"

LDVAnalysis::LDVAnalysis()
{
	N=_DEFAULT_TRACE_SIZE; // start with a reasonable default size
	addressesSoFar = 0;
	An_1 = 0;
	An_2 = 0;
	try{
		for(uint64_t i=0; i<N; i++) {
			logArray.push_back(0);
		}

		for(uint64_t i=0; i<_DISTANCE_BINS; i++) {
			distanceVector.push_back(0);
		}
	}
	catch(bad_alloc ex)
	{
		cerr<<"Unable to allocate enough memory! \n";
		exit(1);
	}

	reference_map.clear();
}

LDVAnalysis::~LDVAnalysis()
{

}

void LDVAnalysis::reset()
{
	this->addressesSoFar = 0;
	this->An_1 = 0;
	this->An_2 = 0;

	this->logArray.clear();
	for(uint64_t i=0; i<N; i++) {
		logArray.push_back(0);
	}

	this->distanceVector.clear();
	for(uint64_t i=0; i<_DISTANCE_BINS; i++) {
		distanceVector.push_back(0);
	}

	this->reference_map.clear();
}

void LDVAnalysis::reallocate()
{
	uint64_t newN = 2*N;

	for(uint64_t i=0; i<N; i++) {
		logArray.push_back(0);
	}

	uint64_t k=N/2;
	uint64_t startPos = N-3;
	for(uint64_t i = 2*N-3; ; ) {
			uint64_t j;
			for(j=0;j<k;j++) {
				logArray[i--] = 0;
			}


			for(j=0;j<k;j++) {
				logArray[i--] = logArray[startPos--];
			}

			k/=2;
			if(k == 0) {
				break;
			}
		}
	logArray[1] = 0;
	logArray[0] = logArray[2]+logArray[3];
	N = newN;
}

uint64_t LDVAnalysis::log2_64 (uint64_t value)
{
	const uint64_t deBruijn = 0x07EDD5E59A4E28C2;
	value |= value >> 1;
	value |= value >> 2;
	value |= value >> 4;
	value |= value >> 8;
	value |= value >> 16;
	value |= value >> 32;
	return conversion_table[((uint64_t)((value - (value >> 1))*deBruijn)) >> 58];
}

uint64_t LDVAnalysis::getCurrentInternalSize()
{
	return N;
}


vector<uint64_t> LDVAnalysis::getInternalVector()
{
	return logArray;
}


vector<uint64_t> LDVAnalysis::getDistanceVector()
{
	return distanceVector;
}

uint64_t LDVAnalysis::getProcessedRefs()
{
	return addressesSoFar;
}

uint64_t LDVAnalysis::calculateIntervalDistance(uint64_t a,uint64_t b)
{
	uint64_t refDist = b-a; // inter reference interval distance
	uint64_t logRefDist = log2_64(refDist); // log base 2 of the inter reference distance
	uint64_t start,end;
	uint64_t sum= 0;
	uint64_t offset = a%(1ULL<<logRefDist);

	if(offset!=0)
		start = a - offset + (1ULL<<logRefDist);
	else
		start = a;
	end = start + (1ULL<<logRefDist);

	// If this happens divide by 2 - This new size interval will surely be contained between a and b
	if(end > b)
		{
		logRefDist=logRefDist - 1;
		end = start + (1ULL<<logRefDist);
		}

	//start and end now mark one alligned 2^p-th zone of our reference array
	uint64_t Kth = N/(1ULL<<logRefDist);
	uint64_t P = start/(1ULL<<logRefDist);

	//In logarray the Kths start from K-2
	sum += logArray[Kth-2 + P];

	uint64_t h = 1ULL<<logRefDist;

	//Now keep expanding left
		while(h!=1)
			{
			// second condition checks for overflow
			if((start -h) < a || (start-h)>start )
				h=h>>1;
			else
				{
				start = start-h;
				sum+= logArray[N/h -2 + start/h];
				}
			}
	// And now right
			h = 1ULL<<logRefDist;
			while(h!=1)
			{
			if((end +h) > b)
				h=h>>1;
			else
				{
				sum+= logArray[N/h -2 + end/h];
				end = end+h;
				}

			}
	//Finally kill the possible corner cases
	if(start > a ) sum++;
	if(end < b) sum++;

	return sum;
}

void LDVAnalysis::discountLogArray(uint64_t position)
{
	uint64_t M = N>>1;
	//uint64_t p=1; // N/2^p
	uint64_t pow2_p = 1;
	while (M != 1)
		{
		uint64_t K = position/M;
		pow2_p=pow2_p<<1;
		//K Represents the K-th M/2p-th (half,quarter,eith,etc...)
		uint64_t logIndex = pow2_p-2;
		logIndex+=K;
		logArray[logIndex]--;
		M=M>>1;
		//p++;
		}
	return;
}

void LDVAnalysis::updateLogArray(uint64_t position)
{

	uint64_t M = N>>1;
	//uint64_t p=1; // N/2^p
	uint64_t pow2_p = 1;
	while (M != 1)
		{
		uint64_t K = position/M;
		pow2_p=pow2_p<<1;
		//K Represents the K-th M/2p-th (half,quarter,eith,etc...)
		uint64_t logIndex = pow2_p-2;
		logIndex+=K;
		logArray[logIndex]++;
		M=M>>1;
		//p++;
		}
	return;
}

void LDVAnalysis::do_transaction(uint64_t address)
{
	uint64_t i = addressesSoFar;
	uint64_t stackDistance = 1;
	addressesSoFar++;

	if(addressesSoFar == N) {
		try {
			reallocate();
		}
		catch(bad_alloc ex) {
			cerr<<"Unable to allocate enough memory at reference# "
			      << addressesSoFar<<"! Need "<<N*sizeof(uint64_t)<<" extra bytes! \n";
			exit(1);
		}
	}

	if(reference_map.count(address) == 1) {
		uint64_t prev_ref_pos = reference_map[address];

		//attempting SD calculation for interval [prev_ref_pos,i]
		// if we are closer than 3 elements/positions this is a corner case
		if(i-prev_ref_pos <= 3)	{
			if(i-prev_ref_pos == 3 ) {
				  stackDistance = 1 + An_1 + An_2;
			}
			else {
				//consecutive references
				stackDistance = i-prev_ref_pos;
			}
		}
		else {
			//general case - calculate the stack distance
			stackDistance = calculateIntervalDistance(prev_ref_pos,i);
		}

		// We now have the stack distance
		// Previous reference is no longer on stack, new reference is now top of stack
		An_1 = 1;
		An_2=(prev_ref_pos != (i-1));


		discountLogArray(prev_ref_pos);
		updateLogArray(i);
		reference_map[address]=i;

	}//endif reference_map.count(array[i].address) == 1
	else {
		//no previous reference to same address
		reference_map[address]=i;
		stackDistance = UNSIGNED_INFINITY;
		An_1 = 1;
        An_2 = 1;
		
		//reference_array[i].onStack=TRUE;
		updateLogArray(i);
	}// end else (not encountered before)

	//stackDistance should be available here
	uint64_t logStackDist = log2_64(stackDistance);

	if(logStackDist > 31 ) {
		distanceVector[31]++;
	}
	else {
		distanceVector[logStackDist]++;
	}
}

void LDVAnalysis::print_stats(unsigned core_no)
{
	std::vector<uint64_t> dv = this->getDistanceVector();

	// Print the feature vector in SimPoint format
	{
		std::cout << "T:";
		for(int i=0; i<_DISTANCE_BINS; i++)
		{
			if(i == (_DISTANCE_BINS - 1)) {
				std::cout << i + 1 <<":"<< dv[i];
			}
			else {
				std::cout << i + 1 <<":"<< dv[i] << " ";
			}
		}
		std::cout << std::endl << std::endl;
	}

	// Print the feature vector in SimPoint format
	std::cout << "-----------Core No: " << core_no << "-----------" << std::endl;
	std::cout << "-----------LRU Stack Distances Vector-----------" << std::endl;
	for(int i=0;i<_DISTANCE_BINS;i++)
	{
		std::cout << "d[2^" << i <<"]= "<< dv[i] << std::endl;
	}
	std::cout << "-----------LRU Stack Distances Vector-----------\n" << std::endl;
}

void LDVAnalysis::write_stats(const char *file_name, unsigned core_no)
{
	if(file_name == NULL) {
		perror("The filename is invalid or null\n");
	}

	// Redirect the STDOUT to a file
	std::ofstream out(file_name, std::ofstream::out | std::ofstream::app);
	std::streambuf *coutbuf = std::cout.rdbuf();
	std::cout.rdbuf(out.rdbuf());

	// Print statistics to stdout (captured by this function in a file)
	this->print_stats(core_no);

	// Output to STDOUT again
	std::cout.rdbuf(coutbuf);
}
