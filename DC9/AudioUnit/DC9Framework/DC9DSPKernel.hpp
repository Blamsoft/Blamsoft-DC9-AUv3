/*
	<samplecode>
		<abstract>
			A DSPKernel subclass implementing the realtime signal processing portion of the DC9 audio unit.
		</abstract>
	</samplecode>
*/

#ifndef FilterDSPKernel_hpp
#define FilterDSPKernel_hpp

#import "JukeboxTypes.h"
#import "properties.h"
#import "outputs.h"
#import "dsp.h"
#import "DSPKernel.hpp"
#import "ParameterRamper.hpp"

static inline float convertBadValuesToZero(float x) {
	/*
		Eliminate denormals, not-a-numbers, and infinities.
		Denormals will fail the first test (absx > 1e-15), infinities will fail 
        the second test (absx < 1e15), and NaNs will fail both tests. Zero will
        also fail both tests, but since it will get set to zero that is OK.
	*/
		
	float absx = fabs(x);

    if (absx > 1e-15 && absx < 1e15) {
		return x;
	}

    return 0.0;
}

enum {
    DC9ParamTone = 0,
    DC9ParamDrive,
    DC9ParamDepth,
    DC9ParamLevel,
    DC9ParamMix,
};

static inline double squared(double x) {
    return x * x;
}

/*
	FilterDSPKernel
	Performs our filter signal processing.
	As a non-ObjC class, this is safe to use from render thread.
*/
class DC9DSPKernel : public DSPKernel {
public:
    // MARK: Types
	struct FilterState {
		float x1 = 0.0;
		float x2 = 0.0;
		float y1 = 0.0;
		float y2 = 0.0;
		
		void clear() {
			x1 = 0.0;
			x2 = 0.0;
			y1 = 0.0;
			y2 = 0.0;
		}

		void convertBadStateValuesToZero() {
			/*
				These filters work by feedback. If an infinity or NaN should come 
                into the filter input, the feedback variables can become infinity 
                or NaN which will cause the filter to stop operating. This function
                clears out any bad numbers in the feedback variables.
			*/
			x1 = convertBadValuesToZero(x1);
			x2 = convertBadValuesToZero(x2);
			y1 = convertBadValuesToZero(y1);
			y2 = convertBadValuesToZero(y2);
		}
	};
	
    // MARK: Member Functions

    DC9DSPKernel() {
        properties = new data_t();
        outputs = new outputs_t();
        state = new dsp_t(properties, outputs);
    }

    ~DC9DSPKernel() {
        delete properties;
        delete outputs;
        delete state;
    }
	
	void init(int channelCount, double inSampleRate) {
		sampleRate = float(inSampleRate);
		nyquist = 0.5 * sampleRate;
		inverseNyquist = 1.0 / nyquist;
	}
	
	void reset() {
        state->reset();
	}
	
	void setParameter(AUParameterAddress address, AUValue value) {
        switch (address) {
            case DC9ParamTone:
                toneRamper.set(clamp(value, 0.0f, 11.0f));
                break;
            case DC9ParamDrive:
                driveRamper.set(clamp(value, 0.0f, 11.0f));
                break;
            case DC9ParamLevel:
                levelRamper.set(clamp(value, 0.0f, 11.0f));
                break;
            case DC9ParamMix:
                mixRamper.set(clamp(value, 0.0f, 100.0f));
                break;
        }
	}

	AUValue getParameter(AUParameterAddress address) {
        // Return the goal. It is not thread safe to return the ramping value.
        switch (address) {
            case DC9ParamTone:
                return toneRamper.goal();
            case DC9ParamDrive:
                return driveRamper.goal();
            case DC9ParamLevel:
                return levelRamper.goal();
            case DC9ParamMix:
                return mixRamper.goal();
				
			default: return 0.0f;
        }
	}

	void startRamp(AUParameterAddress address, AUValue value, AUAudioFrameCount duration) override {
        switch (address) {
            case DC9ParamTone:
                toneRamper.startRamp(clamp(value, 0.0f, 11.0f), duration);
                break;
            case DC9ParamDrive:
                driveRamper.startRamp(clamp(value, 0.0f, 11.0f), duration);
                break;
            case DC9ParamLevel:
                levelRamper.startRamp(clamp(value, 0.0f, 11.0f), duration);
                break;
            case DC9ParamMix:
                mixRamper.startRamp(clamp(value, 0.0f, 100.0f), duration);
                break;
		}
	}
	
	void setBuffers(AudioBufferList* inBufferList, AudioBufferList* outBufferList) {
		inBufferListPtr = inBufferList;
		outBufferListPtr = outBufferList;
	}
	
	void process(AUAudioFrameCount frameCount, AUAudioFrameCount bufferOffset) override {
        // For each sample
        for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
            double tone = double(toneRamper.getStep())/11;
            double drive = double(driveRamper.getStep())/11;
            double level = double(levelRamper.getStep())/11;
            double mix = double(mixRamper.getStep())/100;
            
            properties->audio_in_l_connected = true;
            properties->audio_in_r_connected = true;
            properties->audio_out_l_connected = true;
            properties->audio_out_r_connected = true;
            properties->system_sample_rate = sampleRate;
            properties->onoffbypass = 1;
            properties->quality = 1;
            properties->tone_with_cv = tone;
            properties->drive_with_cv = drive;
            properties->level_with_cv = level;
            properties->mix_with_cv = mix;
            
            TJBox_AudioSample *input_buffers[2];
            input_buffers[0] = (float*)inBufferListPtr->mBuffers[0].mData  + bufferOffset + frameIndex;
            input_buffers[1] = (float*)inBufferListPtr->mBuffers[1].mData  + bufferOffset + frameIndex;
            
            TJBox_AudioSample *output_buffers[2];
            output_buffers[0] = (float*)outBufferListPtr->mBuffers[0].mData  + bufferOffset + frameIndex;
            output_buffers[1] = (float*)outBufferListPtr->mBuffers[1].mData  + bufferOffset + frameIndex;
            
            state->process(input_buffers, output_buffers, 1);
        }
    }
	
    // MARK: Member Variables

private:
    data_t *properties;
    outputs_t *outputs;
	dsp_t *state;
	
	float sampleRate = 44100.0;
	float nyquist = 0.5 * sampleRate;
	float inverseNyquist = 1.0 / nyquist;
	
	AudioBufferList* inBufferListPtr = nullptr;
	AudioBufferList* outBufferListPtr = nullptr;

public:

	// Parameters.
    ParameterRamper toneRamper = 0.0;
    ParameterRamper driveRamper = 0.0;
    ParameterRamper levelRamper = 0.0;
    ParameterRamper mixRamper = 0.0;
};

#endif /* FilterDSPKernel_hpp */
