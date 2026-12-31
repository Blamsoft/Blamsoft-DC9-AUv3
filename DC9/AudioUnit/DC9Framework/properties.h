// DC-9 Overdrive Properties
// Copyright 2013 Blamsoft, Inc.
#define AUDIO_IN_L 0
#define AUDIO_IN_R 1
#define AUDIO_OUT_L 0
#define AUDIO_OUT_R 1
#define ONOFFBYPASS_MIN 0
#define ONOFFBYPASS_MAX 2
#define ONOFFBYPASS_OFF 0
#define ONOFFBYPASS_ON 1
#define ONOFFBYPASS_BYPASS 2
#define TONE_MAX 11
#define DRIVE_MAX 11
#define MIX_MAX 11
#define LEVEL_MAX 11
#define QUALITY_MIN 0
#define QUALITY_MAX 3
#define QUALITY_SUPERSAVER 0
#define QUALITY_CONSERVATIVE 1
#define QUALITY_NORMAL 2
#define QUALITY_SPLURGE 3

class data_t {
private:
    int counter;
public:
    // environment
    int master_tune;
    double master_tune_value;
    int system_sample_rate;
    // transport
    double tempo;
    // custom_properties
    int onoffbypass;
    double tone;
    double drive;
    double mix;
    double level;
    int quality;
    // connections
    bool audio_in_l_connected;
    bool audio_in_r_connected;
    bool audio_out_l_connected;
    bool audio_out_r_connected;
    bool cv_in_tone_connected;
    bool cv_in_drive_connected;
    bool cv_in_level_connected;
    bool cv_in_mix_connected;
    // cv in values
    double cv_in_tone_value;
    double cv_in_drive_value;
    double cv_in_level_value;
    double cv_in_mix_value;
    // processed values
    double tone_with_cv_filtered;
    double tone_with_cv_value;
    double drive_with_cv_filtered;
    double drive_with_cv_value;
    double mix_with_cv_filtered;
    double mix_with_cv_value;
    double level_with_cv_filtered;
    double level_with_cv_value;
    double tone_with_cv;
    double drive_with_cv;
    double level_with_cv;
    double mix_with_cv;
    // constructor
    data_t(void) :
        counter(0),
        // environment
        master_tune(0),
        master_tune_value(0.0),
        system_sample_rate(44100),
        // transport
        tempo(128.0),
        // custom_properties
        onoffbypass(0),
        tone(0.0),
        drive(0.0),
        mix(0.0),
        level(0.0),
        quality(0),
        // connections
        audio_in_l_connected(false),
        audio_in_r_connected(false),
        audio_out_l_connected(false),
        audio_out_r_connected(false),
        cv_in_tone_connected(false),
        cv_in_drive_connected(false),
        cv_in_level_connected(false),
        cv_in_mix_connected(false),
        // cv in values
        cv_in_tone_value(0.0),
        cv_in_drive_value(0.0),
        cv_in_level_value(0.0),
        cv_in_mix_value(0.0),
        // processed values
        tone_with_cv_filtered(0.0),
        tone_with_cv_value(0.0),
        drive_with_cv_filtered(0.0),
        drive_with_cv_value(0.0),
        mix_with_cv_filtered(0.0),
        mix_with_cv_value(0.0),
        level_with_cv_filtered(0.0),
        level_with_cv_value(0.0),
        tone_with_cv(0.0),
        drive_with_cv(0.0),
        level_with_cv(0.0),
        mix_with_cv(0.0)
    {}
    // copy
    void copy(data_t *newData) {
        master_tune = newData->master_tune;
        master_tune_value = newData->master_tune_value;
        system_sample_rate = newData->system_sample_rate;
        tempo = newData->tempo;
        onoffbypass = newData->onoffbypass;
        tone = newData->tone;
        drive = newData->drive;
        mix = newData->mix;
        level = newData->level;
        quality = newData->quality;
        audio_in_l_connected = newData->audio_in_l_connected;
        audio_in_r_connected = newData->audio_in_r_connected;
        audio_out_l_connected = newData->audio_out_l_connected;
        audio_out_r_connected = newData->audio_out_r_connected;
        cv_in_tone_connected = newData->cv_in_tone_connected;
        cv_in_drive_connected = newData->cv_in_drive_connected;
        cv_in_level_connected = newData->cv_in_level_connected;
        cv_in_mix_connected = newData->cv_in_mix_connected;
        cv_in_tone_value = newData->cv_in_tone_value;
        cv_in_drive_value = newData->cv_in_drive_value;
        cv_in_level_value = newData->cv_in_level_value;
        cv_in_mix_value = newData->cv_in_mix_value;
        tone_with_cv_filtered = newData->tone_with_cv_filtered;
        tone_with_cv_value = newData->tone_with_cv_value;
        drive_with_cv_filtered = newData->drive_with_cv_filtered;
        drive_with_cv_value = newData->drive_with_cv_value;
        mix_with_cv_filtered = newData->mix_with_cv_filtered;
        mix_with_cv_value = newData->mix_with_cv_value;
        level_with_cv_filtered = newData->level_with_cv_filtered;
        level_with_cv_value = newData->level_with_cv_value;
        tone_with_cv = newData->tone_with_cv;
        drive_with_cv = newData->drive_with_cv;
        level_with_cv = newData->level_with_cv;
        mix_with_cv = newData->mix_with_cv;
    }
    void snapSmoothing(void) {
        counter = 0;
        tone_with_cv_filtered = tone_with_cv;
        drive_with_cv_filtered = drive_with_cv;
        mix_with_cv_filtered = mix_with_cv;
        level_with_cv_filtered = level_with_cv;
    }
    // tick
    void tick(int divider) {
        if (counter == 0) {
            counter = divider;
            counter--;
        }
        else {
            counter--;
            return;
        }
        // Calculate filtered properties and ranged values
        tone_with_cv_filtered = (double)((0.01*44100.0/(double)system_sample_rate)*tone_with_cv + (1.0 - 0.01*44100.0/(double)system_sample_rate)*tone_with_cv_filtered);
        drive_with_cv_filtered = (double)((0.01*44100.0/(double)system_sample_rate)*drive_with_cv + (1.0 - 0.01*44100.0/(double)system_sample_rate)*drive_with_cv_filtered);
        mix_with_cv_filtered = (double)((0.01*44100.0/(double)system_sample_rate)*mix_with_cv + (1.0 - 0.01*44100.0/(double)system_sample_rate)*mix_with_cv_filtered);
        level_with_cv_filtered = (double)((0.01*44100.0/(double)system_sample_rate)*level_with_cv + (1.0 - 0.01*44100.0/(double)system_sample_rate)*level_with_cv_filtered);
        tone_with_cv_value = (double)(0 + 11*tone_with_cv_filtered);
        drive_with_cv_value = (double)(0 + 11*drive_with_cv_filtered);
        mix_with_cv_value = (double)(0 + 11*mix_with_cv_filtered);
        level_with_cv_value = (double)(0 + 11*level_with_cv_filtered);
    }
};


