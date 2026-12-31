#include "JukeboxTypes.h"
#define CONST_DOUBLE_TYPE const TJBox_UInt64
#define TABLE_DOUBLE_TYPE TJBox_UInt64

class gain_t {
private:
public:
	double level;
	double tick(double input);
	gain_t(double l);
};

class mixer_t {
private:
public:
	double mix;
	double tick(int system_sample_rate, double input1, double input2);
	mixer_t(void);
};

class output_buffer_t {
private:
	double tao_1, tao_2;
	double x_prev, x_prev_prev;
	double y_prev, y_prev_prev;
public:
	double tick(int system_sample_rate, double input);
	void reset(void);
	output_buffer_t(void);
};

class tone_filter_t {
private:
	double x_prev, x_prev_prev, x_prev_prev_prev;
	double y_prev, y_prev_prev, y_prev_prev_prev;
	int system_sample_rate_prev;
public:
	double tone;
	double level;
	double tick(int system_sample_rate, double input);
	void reset(void);
	tone_filter_t(void);
};

class clipping_amp_ode_t {
private:
	double v;
	double v_prev;
    double v_prev_prev;
	double C2;
	double R2;
	double Is;
	double Vt;
	double max;
	int system_sample_rate_prev;
public:
	double drive;
	double tick(int system_sample_rate, double input);
	void reset(void);
	clipping_amp_ode_t(void);
};

class clipping_amp_current_filter_t {
private:
	double tao_1;
	double x_prev;
	double y_prev;
public:
	double tick(int system_sample_rate, double input);
	void reset(void);
	clipping_amp_current_filter_t(void);
};

class clipping_amp_input_filter_t {
private:
	double tao_1;
	double x_prev;
	double y_prev;
public:
	double tick(int system_sample_rate, double input);
	void reset(void);
	clipping_amp_input_filter_t(void);
};

class input_buffer_t {
private:
	double tao_1;
	double x_prev;
	double y_prev;
public:
	double tick(int system_sample_rate, double input);
	void reset(void);
	input_buffer_t(void);
};

class simulation_t {
private:
	gain_t *input_gain;
	input_buffer_t *input_buffer;
	clipping_amp_input_filter_t *clipping_amp_input_filter;
	clipping_amp_current_filter_t *clipping_amp_current_filter;
	clipping_amp_ode_t *clipping_amp_ode;
	tone_filter_t *tone_filter;
	output_buffer_t *output_buffer;
	gain_t *output_gain;
	gain_t *dry_gain;
	circular_buffer_t *dry_delay;
	mixer_t *mixer;
public:
	void set_drive(double drive);
	void set_tone(double tone);
	void set_level(double level);
	void set_mix(double mix);
	double tick(int system_sample_rate, double input);
	void reset(void);
	simulation_t(void);
	~simulation_t();
};

