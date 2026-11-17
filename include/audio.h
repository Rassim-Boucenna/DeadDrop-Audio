#ifndef AUDIO_H 
#define AUDIO_H 

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>

#define SAMPLE_RATE 44100
#define SYMBOL_MS 60
#define SYMBOL_SAMPLE 2646 /* (44100 * 60 / 1000) */
#define FADE_MS 5
#define FADE_SAMPLE 221 /* (44100 * 5 / 1000) */

#define FREQ_BIT0 1200.0
#define FREQ_BIT1 1800.0
#define FREQ_SYNC 2400.0

#define AMPLITUDE 28000.0
#define PI 3.14159265358979323846

