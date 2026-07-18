/*
 * flanger.h
 *
 *  Created on: Aug 23, 2023
 *      Author: Kamil
 */

#ifndef INC_FLANGER_H_
#define INC_FLANGER_H_

#include "dsp.h"
#include <arm_math.h>

const float SAMPLING_FREQUENCY = 48828.0f;
const float MIN_FREQUENCY = 0.1 / SAMPLING_FREQUENCY; // Hz[cycles / second]  /  Hz[samples / second]  =  [cycles * seconds / second / sample]
const float MAX_FREQUENCY = 1 / SAMPLING_FREQUENCY;    //  = [ cycles / sample ]; % Target frequency units

const float MIN_PERIOD = floorf(1.0 / MAX_FREQUENCY); // samples per cycle
const float MAX_PERIOD = floorf(1.0 / MIN_FREQUENCY); // make sure we get nice integer period

template<typename T, size_t MAX_DELAY>
struct Flanger {
	Flanger()
		: index(0), frequency(MIN_FREQUENCY), period(MAX_PERIOD), current(delayBuffer) {}

	void setFrequency(float newFrequency) {
		setPeriod(1.0f/newFrequency);
	}

	void setPeriod(float newPeriod) {
		if (newPeriod > MAX_PERIOD) {
			period = MAX_PERIOD;
		}
		else if (newPeriod < MIN_PERIOD) {
			period = MIN_PERIOD;
		}
		else {
			period = floor(newPeriod);
		}
		frequency = 1.0f / period;
	}

	void setDelay(size_t delay) {
		if (delay > MAX_DELAY) {
			this->delay = MAX_DELAY;
		} else {
			this->delay = delay;
		}
	}

	T flange(T sample) {
		T d = 0.5f * delay * (1 - arm_cos_f32(frequency * index));
		T flangedSample = tapInterpolated<T>(MAX_DELAY, delayBuffer, &current, d);
		T out = 0.5f * sample + 0.5f*flangedSample;
		*current = sample;
		cdelay<T>(MAX_DELAY, delayBuffer, &current);
		index = index + 1;
		if (index > period) {
			index = 0;
		}
		return out;
	}

private:
	float32_t index;
	float32_t frequency; // cycles per sample
	float32_t period;
	T delayBuffer[MAX_DELAY] = { 0 };
	size_t delay;
	T* current;
};

#endif /* INC_FLANGER_H_ */
