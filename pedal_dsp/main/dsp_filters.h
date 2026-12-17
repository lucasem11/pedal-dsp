#pragma once

#ifdef ESP_PLATFORM
#include "esp_attr.h"
#define PEDAL_DSP_IRAM IRAM_ATTR
#else
#define PEDAL_DSP_IRAM
#endif

typedef struct { float b0, b1, b2, a1, a2; } dsp_biquad_coef_t;
typedef struct { float z1, z2; } dsp_biquad_estado_t;
typedef enum { DSP_LOWPASS, DSP_HIGHPASS, DSP_PEAK, DSP_LOW_SHELF, DSP_HIGH_SHELF } dsp_filtro_t;

/* Projeto dos coeficientes fora da tarefa de audio, formulas RBJ. */
dsp_biquad_coef_t dsp_biquad_projetar(dsp_filtro_t tipo, float hz, float db, float q);
float dsp_biquad_processar(const dsp_biquad_coef_t *c, dsp_biquad_estado_t *e, float x);
