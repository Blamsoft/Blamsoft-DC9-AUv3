#define SAMPLES_PER_ZERO_CROSSING 512
#define KAISER_BETA 6
#define NUMBER_OF_ZERO_CROSSINGS 5
#define MAX_ORDER 10

class circular_buffer_t;

class resample_t {
	public:
		resample_t(void);
		~resample_t();
		int ccrma(int system_sample_rate,
				  circular_buffer_t *input,  
				  circular_buffer_t *output, 
				  double in_size,
				  double out_size,
				  double rho,
				  bool strict,
				  double *index_double);
		int pirp(circular_buffer_t *input,  
				 circular_buffer_t *output, 
				 double in_size,
				 double out_size,
				 int order,
				 double rho, 
				 bool strict,
				 double *index_double);
	private:
		void create_window(int number_of_zero_crossings);
		// windowed sinc
		double *h;
};
