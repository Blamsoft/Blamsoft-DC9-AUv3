#include <stdio.h>
#include "JukeboxTypes.h"
#include "properties.h"
#include "outputs.h"
#include "circular.h"
#include "simulation.h"
#include "resample.h"
#include "dsp.h"

// --- Public ---
dsp_t::dsp_t(data_t const *const properties_init, outputs_t *const outputs_init) : 
	properties(properties_init), outputs(outputs_init),
	channel_l_active(false), channel_r_active(false),
	d_up_l(0), d_dn_l(0), d_up_r(0), d_dn_r(0) {
	simulation_l = new simulation_t;
	simulation_r = new simulation_t;
	in_samples_l = new circular_buffer_t;
	in_samples_r = new circular_buffer_t;
	up_samples_l = new circular_buffer_t;
	up_samples_r = new circular_buffer_t;
	dist_samples_l = new circular_buffer_t;
	dist_samples_r = new circular_buffer_t;
	out_samples_l = new circular_buffer_t;
	out_samples_r = new circular_buffer_t;
	resampler = new resample_t;
}

dsp_t::~dsp_t() {
	delete simulation_l;
	delete simulation_r;
	delete in_samples_l;
	delete in_samples_r;
	delete up_samples_l;
	delete up_samples_r;
	delete dist_samples_l;
	delete dist_samples_r;
	delete out_samples_l;
	delete out_samples_r;
	delete resampler;
}

void dsp_t::reset(void) {
	channel_l_active = false;
	channel_r_active = false;
	d_up_l = 0.0;
	d_dn_l = 0.0;
	d_up_r = 0.0;
	d_dn_r = 0.0;
	in_samples_l->clear();
	in_samples_r->clear();
	up_samples_l->clear();
	up_samples_r->clear();
	dist_samples_l->clear();
	dist_samples_r->clear();
	out_samples_l->clear();
	out_samples_r->clear();
	simulation_l->reset();
	simulation_r->reset();
}

void dsp_t::init(dsp_t const *const prev) {
	if (prev) {
	}
}

void dsp_t::transport(double play_position) {
	if (play_position == 0.0) {
	}
}	

void dsp_t::process(TJBox_AudioSample **input_buffers, TJBox_AudioSample **output_buffers, int batch_size) {
	int internal_sample_rate = 44100;
	if (properties->quality == QUALITY_SUPERSAVER) {
		internal_sample_rate = 1*44100;
	}
	else if (properties->quality == QUALITY_CONSERVATIVE) {
		internal_sample_rate = 2*44100;
	}
	else if (properties->quality == QUALITY_NORMAL) {
		internal_sample_rate = 4*44100;
	}
	else if (properties->quality == QUALITY_SPLURGE) {
		internal_sample_rate = 8*44100;
	}
	// silence detection
	for (int i = 0; i < batch_size; i++) {
		if (input_buffers[AUDIO_IN_L][i] > kJBox_SilentThreshold || input_buffers[AUDIO_IN_L][i] < -kJBox_SilentThreshold) channel_l_active = true;
		if (input_buffers[AUDIO_IN_R][i] > kJBox_SilentThreshold || input_buffers[AUDIO_IN_R][i] < -kJBox_SilentThreshold) channel_r_active = true;
	}
    for (int i = 0; i < batch_size; i++) {
		((data_t*)properties)->tick(1);
		simulation_l->set_drive(properties->drive_with_cv_filtered);
		simulation_r->set_drive(properties->drive_with_cv_filtered);
		simulation_l->set_tone(properties->tone_with_cv_filtered);
		simulation_r->set_tone(properties->tone_with_cv_filtered);
		simulation_l->set_mix(properties->mix_with_cv_filtered);
		simulation_r->set_mix(properties->mix_with_cv_filtered);
		simulation_l->set_level(properties->level_with_cv_filtered);
		simulation_r->set_level(properties->level_with_cv_filtered);
		if (channel_l_active && properties->onoffbypass == ONOFFBYPASS_ON && properties->audio_in_l_connected && properties->audio_out_l_connected) {
			if (properties->system_sample_rate == internal_sample_rate) {
				output_buffers[AUDIO_OUT_L][i] = (TJBox_AudioSample)simulation_l->tick(properties->system_sample_rate, input_buffers[AUDIO_IN_L][i]);
			}
			else {
				do {
					in_samples_l->pushSample(input_buffers[AUDIO_IN_L][i]);
					int up_size = resampler->ccrma(internal_sample_rate, in_samples_l, up_samples_l, 1, 42, (double)internal_sample_rate/properties->system_sample_rate, false, &d_up_l);
					//int up_size = resampler->pirp(in_samples_l, up_samples_l, 1, 42, 2, (double)internal_sample_rate/properties->system_sample_rate, false, &d_up_l);
					while (up_size > 0) {
						dist_samples_l->pushSample(simulation_l->tick(internal_sample_rate, up_samples_l->popSample()));
						up_size--;
					}
					resampler->ccrma(properties->system_sample_rate, dist_samples_l, out_samples_l, dist_samples_l->offset(), 42, (double)properties->system_sample_rate/internal_sample_rate, false, &d_dn_l);
				} while (out_samples_l->offset() < 1);
				output_buffers[AUDIO_OUT_L][i] = (TJBox_AudioSample)out_samples_l->popSample();
            }
		}
		else if (channel_l_active && properties->onoffbypass == ONOFFBYPASS_BYPASS && properties->audio_in_l_connected && properties->audio_out_l_connected) {
			output_buffers[AUDIO_OUT_L][i] = input_buffers[AUDIO_IN_L][i];
		}
		else {
			output_buffers[AUDIO_OUT_L][i] = 0;
		}
		if (channel_r_active && properties->onoffbypass == ONOFFBYPASS_ON && properties->audio_in_r_connected && properties->audio_out_r_connected) {
			if (properties->system_sample_rate == internal_sample_rate) {
				output_buffers[AUDIO_OUT_R][i] = (TJBox_AudioSample)simulation_r->tick(properties->system_sample_rate, input_buffers[AUDIO_IN_R][i]);
			}
			else {
				do {
					in_samples_r->pushSample(input_buffers[AUDIO_IN_R][i]);
					int up_size = resampler->ccrma(internal_sample_rate, in_samples_r, up_samples_r, 1, 42, (double)internal_sample_rate/properties->system_sample_rate, false, &d_up_r);
					//int up_size = resampler->pirp(in_samples_r, up_samples_r, 1, 42, 2, (double)internal_sample_rate/properties->system_sample_rate, false, &d_up_r);
					while (up_size > 0) {
						dist_samples_r->pushSample(simulation_r->tick(internal_sample_rate, up_samples_r->popSample()));
						up_size--;
					}
					resampler->ccrma(properties->system_sample_rate, dist_samples_r, out_samples_r, dist_samples_r->offset(), 42, (double)properties->system_sample_rate/internal_sample_rate, false, &d_dn_r);
				} while (out_samples_r->offset() < 1);
				output_buffers[AUDIO_OUT_R][i] = (TJBox_AudioSample)out_samples_r->popSample();
			}
		}
		else if (channel_r_active && properties->onoffbypass == ONOFFBYPASS_BYPASS && properties->audio_in_r_connected && properties->audio_out_r_connected) {
			output_buffers[AUDIO_OUT_R][i] = input_buffers[AUDIO_IN_R][i];
		}
		else {
			output_buffers[AUDIO_OUT_R][i] = 0;
		}
		// mono to stereo splitter
		if (properties->audio_in_l_connected && properties->audio_out_l_connected && !properties->audio_in_r_connected && properties->audio_out_r_connected) {
			output_buffers[AUDIO_OUT_R][i] = output_buffers[AUDIO_OUT_L][i];
		}
		if (!properties->audio_in_l_connected && properties->audio_out_l_connected && properties->audio_in_r_connected && properties->audio_out_r_connected) {
			output_buffers[AUDIO_OUT_L][i] = output_buffers[AUDIO_OUT_R][i];
		}
	}
	// Check LED
	if (properties->onoffbypass == ONOFFBYPASS_ON && (properties->audio_in_l_connected || properties->audio_in_r_connected)) {
		outputs->check_led = true;
	}
	else {
		outputs->check_led = false;
	}
	// silence detection
	channel_l_active = false;
	channel_r_active = false;
	for (int i = 0; i < batch_size; i++) {
		if (output_buffers[AUDIO_IN_L][i] > kJBox_SilentThreshold || output_buffers[AUDIO_IN_L][i] < -kJBox_SilentThreshold) channel_l_active = true;
		if (output_buffers[AUDIO_IN_R][i] > kJBox_SilentThreshold || output_buffers[AUDIO_IN_R][i] < -kJBox_SilentThreshold) channel_r_active = true;
	}
}
