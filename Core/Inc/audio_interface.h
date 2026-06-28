/*
 * audio_interface.h
 *
 *  Created on: May 13, 2025
 *      Author: Kamil
 */

#ifndef INC_AUDIO_INTERFACE_H_
#define INC_AUDIO_INTERFACE_H_

#include "dsp_constants.h"

#ifdef __cplusplus
extern "C" {
#endif

//
// Constants
//
#define BUFFER_SIZE       256
#define HALF_BUFFER_SIZE  (BUFFER_SIZE/2)
const uint16_t MIN_DELAY = 10;
const uint16_t MAX_DELAY = 4890;


const uint32_t PARAM_DEAD_ZONE = (0.01*FLOAT_TO_UINT12);
typedef enum {
  PARAMETER_FREQUENCY = 0,
  PARAMETER_DELAY = 1
} Parameter;
#define PARAMETERS 2


//
// Variables
//
extern volatile int16_t *inBufPtr;
extern volatile int16_t *outBufPtr;

extern volatile uint8_t dataReady;
extern volatile uint8_t effectOn;
extern volatile uint8_t effectSwitchDown;

extern volatile uint32_t params[PARAMETERS];
extern uint32_t oldParams[PARAMETERS];



//
// Functions
//
void setFlangerParam(Parameter parameter, uint32_t intVal);

void initializeInterface();
void processAudio();

#ifdef __cplusplus
}
#endif

#endif /* INC_AUDIO_INTERFACE_H_ */
