#define BUFFER_SIZE 1024

class circular_buffer_t {
private:
	double *samples;
	int head;
	int tail;

public:
	circular_buffer_t(void);
	~circular_buffer_t();
	inline void pushSample(double sample);
	inline double popSample();
	inline double readSample(int i);
	inline void moveTail(int i);
	inline bool isEmpty();
	inline int offset();
	inline void clear();
	inline void sync();
	inline double delayed(double d);
};

// circular_buffer_t
inline void circular_buffer_t::pushSample(double sample) {
	samples[head++] = sample;
	if (head >= BUFFER_SIZE) {
		head %= BUFFER_SIZE;
	}
}

inline double circular_buffer_t::popSample(void) {
	double sample = samples[tail++];
	if (tail >= BUFFER_SIZE) {
		tail %= BUFFER_SIZE;
	}
	return sample;
}

inline double circular_buffer_t::readSample(int i) {
	#if BLAM_DEBUG
	if (i >= offset()) {
		WriteDebug("Error! Read overrun, %d, %d\n", i, offset());
	}
	else if (i < -BUFFER_SIZE) {
		WriteDebug("Error! Read underrun, %d\n", i);
	}
	#endif
	i += tail;
	if (i < 0) {
		i += BUFFER_SIZE;
	}
	if (i >= BUFFER_SIZE) {
		i %= BUFFER_SIZE;
	}
	return samples[i];
}

inline void circular_buffer_t::moveTail(int i) {
	tail += i;
	if (tail >= BUFFER_SIZE) {
		tail %= BUFFER_SIZE;
	}
}

inline bool circular_buffer_t::isEmpty(void) {
	return tail == head;
}

inline int circular_buffer_t::offset(void) {
	if (head < tail) {
		return head + BUFFER_SIZE - tail;
	}
	else {
		return head - tail;
	}
}

inline void circular_buffer_t::clear(void) {
	for (int i = 0; i < BUFFER_SIZE; i++) {
		samples[i] = 0;
	}
	head = tail = 0;
}

inline void circular_buffer_t::sync(void) {
	tail = head;
}

inline double circular_buffer_t::delayed(double d) {
	// order 1
	int i0 = (int)d;
	int i1 = i0 + 1;
	if (i0 < 1) {
		i0 = 1;
	}
	if (i1 < 1) {
		i1 = 1;
	}
	double frac = d - i0;
	return (1-frac)*readSample(-i0) + frac*readSample(-i1);
	/*
	// order 2
	int i1 = (int)(d+0.5);
	int i0 = i1 - 1;
	int i2 = i1 + 1;
	if (i0 < 1) {
		i0 = 1;
	}
	if (i1 < 1) {
		i1 = 1;
	}
	if (i2 < 1) {
		i2 = 1;
	}
	double eta = d - i1;
	double delta = 1 + eta;
	return (delta-1)*(delta-2)*0.5*readSample(-i0) - delta*(delta-2)*readSample(-i1) + delta*(delta-1)*0.5*readSample(-i2);
	*/
}

