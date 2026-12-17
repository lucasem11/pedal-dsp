#include "dsp_filters.h"
#include <math.h>

dsp_biquad_coef_t dsp_biquad_projetar(dsp_filtro_t tipo, float hz, float db, float q)
{
    if (tipo >= DSP_PEAK && db == 0) return (dsp_biquad_coef_t){1, 0, 0, 0, 0};
    const double w = 6.283185307179586 * hz / 48000.0;
    const double co = cos(w), si = sin(w), A = pow(10.0, db / 40.0);
    const double alpha = si / (2.0 * q), shelf = si * sqrt(2.0 * A);
    double b0, b1, b2, a0, a1, a2;
    if (tipo == DSP_LOWPASS || tipo == DSP_HIGHPASS) {
        b0 = (1 + (tipo == DSP_LOWPASS ? -co : co)) / 2;
        b1 = (tipo == DSP_LOWPASS ? 2 : -2) * b0; b2 = b0;
        a0 = 1 + alpha; a1 = -2 * co; a2 = 1 - alpha;
    } else if (tipo == DSP_PEAK) {
        b0 = 1 + alpha*A; b1 = -2*co; b2 = 1-alpha*A;
        a0 = 1+alpha/A; a1 = -2*co; a2 = 1-alpha/A;
    } else if (tipo == DSP_LOW_SHELF) {
        b0 = A*((A+1)-(A-1)*co+shelf);
        b1 = 2*A*((A-1)-(A+1)*co);
        b2 = A*((A+1)-(A-1)*co-shelf);
        a0 = (A+1)+(A-1)*co+shelf;
        a1 = -2*((A-1)+(A+1)*co);
        a2 = (A+1)+(A-1)*co-shelf;
    } else {
        b0 = A*((A+1)+(A-1)*co+shelf);
        b1 = -2*A*((A-1)+(A+1)*co);
        b2 = A*((A+1)+(A-1)*co-shelf);
        a0 = (A+1)-(A-1)*co+shelf;
        a1 = 2*((A-1)-(A+1)*co);
        a2 = (A+1)-(A-1)*co-shelf;
    }
    return (dsp_biquad_coef_t){(float)(b0/a0), (float)(b1/a0), (float)(b2/a0),
                              (float)(a1/a0), (float)(a2/a0)};
}

float PEDAL_DSP_IRAM dsp_biquad_processar(const dsp_biquad_coef_t *c, dsp_biquad_estado_t *e, float x)
{
    const float y = c->b0*x + e->z1;
    e->z1 = c->b1*x - c->a1*y + e->z2;
    e->z2 = c->b2*x - c->a2*y;
    if (fabsf(e->z1) < 1e-20f) e->z1 = 0;
    if (fabsf(e->z2) < 1e-20f) e->z2 = 0;
    return y;
}
