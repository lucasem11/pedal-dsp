/* Apenas host: renderiza blocos pelo DSP real e informa tamanhos das estruturas. */
#include "custom_effect.h"
#include "effect_engine.h"
size_t teste_tamanho_config(void) { return sizeof(personalizado_config_t); }
size_t teste_tamanho_motor(void) { return sizeof(motor_efeitos_t); }
size_t teste_tamanho_custom(void) { return sizeof(personalizado_motor_t); }
uint32_t teste_render_cadeia(personalizado_cadeia_t *e, const int32_t *x, int32_t *y, size_t n)
{
    uint32_t limites = 0;
    for (size_t i=0; i<n; ++i) {
        bool saturou, limitou;
        y[i] = personalizado_cadeia_processar(e, x[i], &saturou, &limitou);
        limites += limitou;
    }
    return limites;
}
void teste_render_motor(personalizado_motor_t *e, const int32_t *x, int32_t *y, size_t n)
{
    for (size_t i=0; i<n; ++i) { bool s, l; y[i] = personalizado_motor_processar(e, x[i], &s, &l); }
}
