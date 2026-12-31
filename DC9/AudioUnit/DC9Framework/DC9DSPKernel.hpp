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

static inline float finiteParameter(float value, float low, float high) {
	// std::min/std::max keep a NaN. A parameter event of NaN or Inf must stay
	// inside the published range.
	if (!(value >= low)) {
		return low;
	}
	if (value > high) {
		return high;
	}
	return value;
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
		if (!(sampleRate >= 1.0f)) {
			sampleRate = 44100.0f;
		}
		nyquist = 0.5 * sampleRate;
		inverseNyquist = 1.0 / nyquist;
		channelCount_ = channelCount;
	}
	
	void reset() {
        // Keep the host sample rate and the current parameter goals.
        // Clear delay, filter, and resampler memory so a reset cannot leak
        // the previous render.
        toneRamper.set(toneRamper.goal());
        driveRamper.set(driveRamper.goal());
        levelRamper.set(levelRamper.goal());
        mixRamper.set(mixRamper.goal());
        properties->system_sample_rate = (int)sampleRate;
        properties->tone_with_cv = double(toneRamper.goal()) / 11.0;
        properties->drive_with_cv = double(driveRamper.goal()) / 11.0;
        properties->level_with_cv = double(levelRamper.goal()) / 11.0;
        properties->mix_with_cv = double(mixRamper.goal()) / 100.0;
        properties->snapSmoothing();
        state->reset();
        exceededMaximumFrames = false;
	}
	
	void setParameter(AUParameterAddress address, AUValue value) {
        switch (address) {
            case DC9ParamTone:
                toneRamper.set(finiteParameter(value, 0.0f, 11.0f));
                break;
            case DC9ParamDrive:
                driveRamper.set(finiteParameter(value, 0.0f, 11.0f));
                break;
            case DC9ParamLevel:
                levelRamper.set(finiteParameter(value, 0.0f, 11.0f));
                break;
            case DC9ParamMix:
                mixRamper.set(finiteParameter(value, 0.0f, 100.0f));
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
                toneRamper.startRamp(finiteParameter(value, 0.0f, 11.0f), duration);
                break;
            case DC9ParamDrive:
                driveRamper.startRamp(finiteParameter(value, 0.0f, 11.0f), duration);
                break;
            case DC9ParamLevel:
                levelRamper.startRamp(finiteParameter(value, 0.0f, 11.0f), duration);
                break;
            case DC9ParamMix:
                mixRamper.startRamp(finiteParameter(value, 0.0f, 100.0f), duration);
                break;
		}
	}
	
	void setBuffers(AudioBufferList* inBufferList, AudioBufferList* outBufferList) {
		inBufferListPtr = inBufferList;
		outBufferListPtr = outBufferList;
	}
	
	void process(AUAudioFrameCount frameCount, AUAudioFrameCount bufferOffset) override {
        if (inBufferListPtr == nullptr || outBufferListPtr == nullptr ||
            inBufferListPtr->mNumberBuffers < 1 || outBufferListPtr->mNumberBuffers < 1 ||
            inBufferListPtr->mBuffers[0].mData == nullptr || outBufferListPtr->mBuffers[0].mData == nullptr ||
            frameCount > maximumFramesToRender) {
            exceededMaximumFrames = true;
            return;
        }
        exceededMaximumFrames = false;

        float *inL = (float *)inBufferListPtr->mBuffers[0].mData + bufferOffset;
        bool stereoIn = inBufferListPtr->mNumberBuffers > 1 && inBufferListPtr->mBuffers[1].mData != nullptr;
        float *inR = stereoIn ? (float *)inBufferListPtr->mBuffers[1].mData + bufferOffset : inL;
        float *outL = (float *)outBufferListPtr->mBuffers[0].mData + bufferOffset;
        bool stereoOut = outBufferListPtr->mNumberBuffers > 1 && outBufferListPtr->mBuffers[1].mData != nullptr;
        float rightOut[1];
        float *outR = stereoOut ? (float *)outBufferListPtr->mBuffers[1].mData + bufferOffset : rightOut;

        // For each sample
        for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
            double tone = double(toneRamper.getStep())/11;
            double drive = double(driveRamper.getStep())/11;
            double level = double(levelRamper.getStep())/11;
            double mix = double(mixRamper.getStep())/100;
            
            properties->audio_in_l_connected = true;
            properties->audio_in_r_connected = stereoIn;
            properties->audio_out_l_connected = true;
            properties->audio_out_r_connected = stereoOut;
            properties->system_sample_rate = sampleRate;
            properties->onoffbypass = 1;
            properties->quality = 1;
            properties->tone_with_cv = tone;
            properties->drive_with_cv = drive;
            properties->level_with_cv = level;
            properties->mix_with_cv = mix;
            
            TJBox_AudioSample *input_buffers[2];
            input_buffers[0] = inL + frameIndex;
            input_buffers[1] = inR + frameIndex;
            
            TJBox_AudioSample *output_buffers[2];
            output_buffers[0] = outL + frameIndex;
            output_buffers[1] = stereoOut ? outR + frameIndex : rightOut;
            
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
	bool exceededMaximumFrames = false;
	int channelCount_ = 2;

public:
	AUAudioFrameCount maximumFramesToRender = 512;

#ifdef KERNEL_TEST
	float testSampleRate() const { return sampleRate; }
	bool testExceeded() const { return exceededMaximumFrames; }
#endif


	// Parameters.
    ParameterRamper toneRamper = 0.0;
    ParameterRamper driveRamper = 0.0;
    ParameterRamper levelRamper = 0.0;
    ParameterRamper mixRamper = 0.0;
};

#endif /* FilterDSPKernel_hpp */
