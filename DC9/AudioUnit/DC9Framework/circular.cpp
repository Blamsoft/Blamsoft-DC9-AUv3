#include "circular.h"

circular_buffer_t::circular_buffer_t(void) :
	samples(new double[BUFFER_SIZE]),
	head(0),
	tail(0) {
	for (int i = 0; i < BUFFER_SIZE; i++) {
		samples[i] = 0;
	}
}

circular_buffer_t::~circular_buffer_t() {
	delete[] samples;
}


