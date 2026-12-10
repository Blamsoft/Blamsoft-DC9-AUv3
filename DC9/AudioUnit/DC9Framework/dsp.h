class dsp_t {
private:
	class simulation_t *simulation_l;
	class simulation_t *simulation_r;
	class circular_buffer_t *in_samples_l;
	class circular_buffer_t *in_samples_r;
	class circular_buffer_t *up_samples_l;
	class circular_buffer_t *up_samples_r;
	class circular_buffer_t *dist_samples_l;
	class circular_buffer_t *dist_samples_r;
	class circular_buffer_t *out_samples_l;
	class circular_buffer_t *out_samples_r;
	class resample_t *resampler;
	double d_up_l;
	double d_dn_l;
	double d_up_r;
	double d_dn_r;
	bool channel_l_active;
	bool channel_r_active;
	// GUI Interface
	class data_t const *const properties;
	class outputs_t *const outputs;
public:
	// Public Interface
	dsp_t(data_t const *const properties_init, outputs_t *const outputs_init);
	~dsp_t();
	void reset(void);
	void init(dsp_t const *const prev);
	void process(TJBox_AudioSample **input_buffers, TJBox_AudioSample **output_buffers, int batch_size);
	void transport(double play_position);
};
