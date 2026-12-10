#include <math.h>
#include "circular.h"
#include "resample.h"

#define PI 3.14159265359

static inline int quickFloor(double value) {
	if (value < 0) {
		return (int)value - 1;
	}
	else {
		return (int)value;
	}
}

// kaiser
static unsigned int factorial(unsigned int x) {
	unsigned int accumulator;
	if (x <= 1) {
		return 1;
	}
	accumulator = x*factorial(x-1);
	return accumulator;
}

static double bessel(double x) {
	double y = 0;
	for (int k = 0; k < 10; k++) {
		y += pow(pow(x/2, k)/factorial((unsigned int)k), 2);
	}
	return y;
}

static double kaiser(int n, int M, int beta) {
	// see sasp/Kaiser_Window.html
	if (n > M/2) {
		return 0.0;
	}
	else {
		return bessel(beta*sqrt(1 - pow((double)n/((double)M/2), 2)))/bessel((double)beta);
	}
}

static double sinc(double x) {
	if (x == 0) {
		return 1;
	}
	else {
		return sin((double)PI*x)/((double)PI*x);
	}
}

resample_t::resample_t(void) {
	int h_size = SAMPLES_PER_ZERO_CROSSING*NUMBER_OF_ZERO_CROSSINGS;
	h = new double[h_size];
	create_window(NUMBER_OF_ZERO_CROSSINGS);
}

resample_t::~resample_t() {
	delete[] h;
}

void resample_t::create_window(int number_of_zero_crossings) {
	int h_size = SAMPLES_PER_ZERO_CROSSING*number_of_zero_crossings;
	int M = 2*h_size;
	int j = 0;
	for (double i = 0; i < number_of_zero_crossings; i += 1.0/SAMPLES_PER_ZERO_CROSSING) {
		h[j] = sinc(i)*kaiser(j, M, KAISER_BETA);
		//WriteDebug("w[%d] = %f, M = %d\n", j, h[j], M);
		j++;
	}
}

int resample_t::ccrma(int system_sample_rate,
					  circular_buffer_t *input,  
					  circular_buffer_t *output, 
					  double in_size,
					  double out_size,
					  double rho,
					  bool strict,
					  double *index_double) {
	bool downsampling;
	if (rho >= 1.0) {
		downsampling = false;
	}
	else {
		downsampling = true;
	}
	// ccrma.stanford.edu/~jos/resample
	int h_size = SAMPLES_PER_ZERO_CROSSING*NUMBER_OF_ZERO_CROSSINGS;
	// receive the index
	double i_double = *index_double;	
	// rho compensation
	if ((in_size - i_double)*rho <= (out_size - 1) && strict == true) {
		//WriteDebug("Need more samples! %f, %d\n", (in_size - 0.5 - i_double)*rho, out_size);
		rho = (out_size - (double)0.999)/(in_size - i_double);
	}
	else if ((i_double + out_size/rho - in_size) <= -2 && strict == true) {
		//WriteDebug("Need less samples! %f\n", (i_double + out_size/rho - in_size));
		rho = out_size/((double)-1.999 - i_double + in_size);
	}
	double B = 2*20000*rho/system_sample_rate;
	double l_double_incr;
	if (downsampling) { // down
		l_double_incr = B*SAMPLES_PER_ZERO_CROSSING;
	}
	else { // up
		l_double_incr = SAMPLES_PER_ZERO_CROSSING;
	}
	// latency calculation
	int k_max;
	if (downsampling) { // down
		k_max = (int)ceil((double)NUMBER_OF_ZERO_CROSSINGS/B);
	}
	else { // up
		k_max = NUMBER_OF_ZERO_CROSSINGS;
	}
	// process
	int j = 0;
	while (i_double < in_size && j < out_size) {
		int i_int = quickFloor(i_double);
		double P = i_double - i_int;
		// left side convolution
		double l_double;
		if (downsampling) { // down
			double Pp = B*P;
			l_double = Pp*SAMPLES_PER_ZERO_CROSSING;
		}
		else { // up
			l_double = P*SAMPLES_PER_ZERO_CROSSING;
		}
		double sum = 0.0;
		int k = 0;
		while (l_double < h_size) {
			#if BLAM_DEBUG
			if (l_double < 0) {
				WriteDebug("Error: Optimization of floor\n");
			}
			#endif
			int l_int = (int)l_double; // Always positive - floor(l_double);
			double eta = l_double - l_int;
			double diff;
			if (l_int+1 == h_size) {
				diff = 0.0 - h[l_int];
			}
			else {
				diff = h[l_int+1] - h[l_int];
			}
			#if BLAM_DEBUG
			if (l_int+1 > h_size) {
				WriteDebug("Bad h access: %d\n", l_int+1);
			}
			#endif
			sum += input->readSample(i_int-k-k_max)*(h[l_int] + eta*diff);
			k++;
			l_double += l_double_incr;
		}
		// right side convolution
		if (downsampling) {
			double Pp = B*(1 - P);
			l_double = Pp*SAMPLES_PER_ZERO_CROSSING;
		}
		else { // up
			P = 1 - P;
			l_double = P*SAMPLES_PER_ZERO_CROSSING;
		}
		k = 0;
		while (l_double < h_size) {
			#if BLAM_DEBUG
			if (l_double < 0) {
				WriteDebug("Error: Optimization of floor\n");
			}
			#endif
			int l_int = (int)l_double; // Always positive - floor(l_double);
			double eta = l_double - l_int;
			double diff;
			if (l_int+1 == h_size) {
				diff = 0.0 - h[l_int];
			}
			else {
				diff = h[l_int+1] - h[l_int];
			}
			#if BLAM_DEBUG
			if (l_int+1 > h_size) {
				WriteDebug("Bad h access: %d\n", l_int+1);
			}
			#endif
			sum += input->readSample(i_int+1+k-k_max)*(h[l_int] + eta*diff);
			k++;
			l_double += l_double_incr;
		}
		if (downsampling) { // down
			output->pushSample(sum*B);
		}
		else { // up
			output->pushSample(sum);
		}
		i_double += 1/rho;
		j++;
	}
	i_double -= in_size;
	input->moveTail((int)in_size);
	// store the index
	*index_double = i_double;
	return j;
}

static inline double lagrange(double delta, int N, int n) {
	// explicit formulas
	if (N == 0) {
		return 1.0;
	}
	else if (N == 1) {
		if (n == 0) {
			return 1 - delta;
		}
		else if (n == 1) {
			return delta;
		}
		else {
			return 0;
		}
	}
	else if (N == 2) {
		if (n == 0) {
			return 0.5*(delta - 1)*(delta - 2);
		}
		else if (n == 1) {
			return -delta*(delta - 2);
		}
		else if (n == 2) {
			return 0.5*delta*(delta - 1);
		}
		else {
			return 0;
		}
	}
	else if (N == 3) {
		if (n == 0) {
			return -(delta - 1)*(delta - 2)*(delta - 3)/6;
		}
		else if (n == 1) {
			return 0.5*delta*(delta - 2)*(delta - 3);
		}
		else if (n == 2) {
			return -0.5*delta*(delta - 1)*(delta - 3);
		}
		else if (n == 3) {
			return delta*(delta - 1)*(delta - 2)/6;
		}
		else {
			return 0;
		}
	}
	// closed form
	double h = 1.0;
	for (int k = 0; k <= N; k++) {
		if (k != n) {
			h *= (delta-k)/(n-k);
		}
	}
	return h;
}

int resample_t::pirp(circular_buffer_t *input,  
					 circular_buffer_t *output, 
					 double in_size,
					 double out_size,
					 int order,
					 double rho, 
					 bool strict,
					 double *index_double) {
	// receive the index
	double i_double = *index_double;
	// process
	int j = 0;
	double loop_test = 0.0;
	if (order % 2 == 0) { // even order
		loop_test = in_size - (double)0.5;
	}
	else { // odd order
		loop_test = (double)in_size;
	}
	if ((loop_test - i_double)*rho <= (out_size - 1) && strict == true) {
		//WriteDebug("Need more samples! %f, %d\n", (in_size - 0.5 - i_double)*rho, out_size);
		rho = (out_size - (double)0.999)/(loop_test - i_double);
	}
	else if ((i_double + out_size/rho - in_size) <= -2 && strict == true) {
		//WriteDebug("Need less samples! %f\n", (i_double + out_size/rho - in_size));
		rho = out_size/((double)-1.999 - i_double + in_size);
	}
	while (i_double < loop_test && j < out_size) {
		double delta = 0.0;
		int i_int;
		if (order % 2 == 0) { // even order
			i_int = quickFloor(i_double+(double)0.5); // round
			double eta = i_int - i_double;
			delta = order/2 + eta;
		}
		else { // odd order
			i_int = quickFloor(i_double); // floor
			delta = ceil((double)order/2) - i_double + i_int;
		}
		double out_sample = 0.0;
		double h_pirp[MAX_ORDER+1];
		for (int n = 0; n < order+1; n++) {
			h_pirp[n] = lagrange(delta, order, n);
			out_sample += input->readSample(i_int-n)*h_pirp[n];
		}
		output->pushSample(out_sample);
		i_double += 1/rho;
		j++;
		#if BLAM_DEBUG
		if (i_int >= in_size) {
			WriteDebug("Woah! i_int = %d\n", i_int);
		}
		#endif
	}
	//while (j < out_size && strict == true) {
	//	WriteDebug("Stop Gap! in_size = %f\n", in_size);
	//	output->pushSample(output->readSample(-1));
	//	j++;
	//}
	i_double -= in_size;
	input->moveTail((int)in_size);
	// store the index
	*index_double = i_double;
	return j;
}