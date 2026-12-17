#include "custom_effect.h"
#include "custom_tables.h"
#include <math.h>
#include <string.h>

#define TETO_PCM24 6710885
#define FADE_AMOSTRAS 480U

const personalizado_campo_t personalizado_campos[] = {
#define CAMPO(nome, minimo, maximo, padrao) {#nome, offsetof(personalizado_parametros_t, nome), minimo, maximo, padrao},
    PERSONALIZADO_CAMPOS(CAMPO)
#undef CAMPO
};
const size_t personalizado_num_campos = sizeof(personalizado_campos)/sizeof(personalizado_campos[0]);

void personalizado_padrao(personalizado_parametros_t *p)
{
    for (size_t i=0; i<personalizado_num_campos; ++i)
        *(int32_t *)((char *)p+personalizado_campos[i].offset) = personalizado_campos[i].padrao;
}

bool personalizado_validar(const personalizado_parametros_t *p)
{
    if (p == NULL) return false;
    for (size_t i=0; i<personalizado_num_campos; ++i) {
        const personalizado_campo_t *f = &personalizado_campos[i];
        const int32_t v = *(const int32_t *)((const char *)p+f->offset);
        if (v < f->minimo || v > f->maximo) return false;
    }
    return true;
}

static float PEDAL_DSP_IRAM curva(float x, int32_t tipo)
{
    const float a = fabsf(x);
    if (tipo == 1 || a >= 8.0f) {
        if (a >= 1.0f) return x < 0 ? -1.0f : 1.0f;
        return x;
    }
    const float indice = a*64.0f;
    const unsigned i = (unsigned)indice;
    const float y = custom_tanh[i] + (custom_tanh[i+1]-custom_tanh[i])*(indice-i);
    return x < 0 ? -y : y;
}

bool personalizado_preparar(const personalizado_parametros_t *p, personalizado_config_t *c)
{
    if (c == NULL || !personalizado_validar(p)) return false;
    c->p = *p;
    c->filtros[0] = dsp_biquad_projetar(DSP_HIGHPASS, (float)p->aperto_hz, 0, .70710678f);
    c->filtros[1] = dsp_biquad_projetar(DSP_LOW_SHELF, 150, (float)p->graves_db, .70710678f);
    c->filtros[2] = dsp_biquad_projetar(DSP_PEAK, 900, (float)p->medios_db, .8f);
    c->filtros[3] = dsp_biquad_projetar(DSP_HIGH_SHELF, 3000, (float)p->agudos_db, .70710678f);
    c->filtros[4] = dsp_biquad_projetar(DSP_LOWPASS, (float)p->brilho_hz, 0, .70710678f);
    c->ganho_estagio = powf(10.0f, (float)p->drive_db/(20.0f*p->estagios));
    c->bias = p->assimetria*.006f;
    c->bias_zero = curva(c->bias, p->curva);
    c->volume = powf(10.0f, p->volume_db/20.0f);
    c->mistura = p->mistura*.01f;
    c->gate_limiar = p->gate_db == -90 ? 0 : powf(10.0f, p->gate_db/20.0f);
    c->eq_entrada[0] = dsp_biquad_projetar(DSP_LOW_SHELF, 120, (float)p->entrada_graves_db, .70710678f);
    c->eq_entrada[1] = dsp_biquad_projetar(DSP_PEAK, 800, (float)p->entrada_medios_db, .8f);
    c->eq_entrada[2] = dsp_biquad_projetar(DSP_HIGH_SHELF, 2500, (float)p->entrada_agudos_db, .70710678f);
    c->eq_entrada_ativos = (p->entrada_graves_db != 0 ? 1U : 0U) |
                          (p->entrada_medios_db != 0 ? 2U : 0U) |
                          (p->entrada_agudos_db != 0 ? 4U : 0U);
    c->eq_saida_ativos = (p->graves_db != 0 ? 1U : 0U) |
                        (p->medios_db != 0 ? 2U : 0U) |
                        (p->agudos_db != 0 ? 4U : 0U);
    return true;
}

void personalizado_cadeia_iniciar(personalizado_cadeia_t *e, const personalizado_config_t *c)
{
    memset(e, 0, sizeof(*e));
    e->config = *c;
    e->gate_aberto = c->gate_limiar == 0;
    e->gate_ganho = e->gate_aberto ? 1.0f : 0;
}

static float PEDAL_DSP_IRAM gate(personalizado_cadeia_t *e, float entrada)
{
    const float a = fabsf(entrada);
    e->envelope *= .9989588757f; /* Seguidor de pico, relaxamento 20 ms. */
    if (a > e->envelope) e->envelope = a;
    const float t = e->config.gate_limiar;
    if (t == 0 || e->envelope >= t) e->gate_aberto = true;
    else if (e->envelope < t*.5f) e->gate_aberto = false; /* Histerese ~6 dB. */
    if (e->gate_aberto) {
        e->gate_ganho += 1.0f/48.0f; /* Ataque 1 ms. */
        if (e->gate_ganho > 1) e->gate_ganho = 1;
    } else {
        e->gate_ganho -= 1.0f/3840.0f; /* Fechamento 80 ms. */
        if (e->gate_ganho < 0) e->gate_ganho = 0;
    }
    return e->gate_ganho;
}

int32_t PEDAL_DSP_IRAM personalizado_cadeia_processar(personalizado_cadeia_t *e, int32_t entrada,
                                      bool *saturou, bool *limitou)
{
    const personalizado_config_t *c = &e->config;
    const float x = entrada*(1.0f/8388608.0f);
    const float seco = e->seco[e->pos_seco];
    e->seco[e->pos_seco] = x;
    if (++e->pos_seco == 12U) e->pos_seco = 0;
    const float g = gate(e, x);
    float filtrada = dsp_biquad_processar(&c->filtros[0], &e->filtros[0], x);
    for (unsigned i=0; i<3; ++i)
        if (c->eq_entrada_ativos & (1U << i))
            filtrada = dsp_biquad_processar(&c->eq_entrada[i], &e->eq_entrada[i], filtrada);
    for (unsigned i=12; i>0; --i) e->entrada_fir[i] = e->entrada_fir[i-1];
    e->entrada_fir[0] = filtrada;
    float molhado = 0;
    unsigned coef = 0;
    *saturou = false;
    for (unsigned fase=0; fase<4; ++fase) {
        float u = 0;
        const unsigned taps = fase == 0 ? 13U : 12U;
        for (unsigned k=0; k<taps; ++k) u += custom_fir_up[coef++]*e->entrada_fir[k];
        for (int32_t estagio=0; estagio<c->p.estagios; ++estagio) {
            u *= c->ganho_estagio;
            *saturou |= fabsf(u) > 1.0f;
            u = curva(u+c->bias, c->p.curva)-c->bias_zero;
            if (estagio == 0 && c->p.estagios == 2) {
                e->interstage += .324768093f*(u-e->interstage); /* LP 12 kHz/192 kHz. */
                u = e->interstage;
            }
        }
        e->saida_fir[e->pos_fir] = u;
        if (++e->pos_fir == 49U) e->pos_fir = 0;
        if (fase == 0) {
            unsigned pos = e->pos_fir;
            for (unsigned k=0; k<49; ++k) {
                if (pos == 0) pos = 49;
                molhado += custom_fir_down[k]*e->saida_fir[--pos];
            }
        }
    }
    const float dc = molhado-e->dc_x + .9973854301f*e->dc_y; /* DC blocker 20 Hz. */
    e->dc_x = molhado; e->dc_y = fabsf(dc) < 1e-20f ? 0 : dc;
    molhado = dc;
    for (unsigned i=0; i<3; ++i)
        if (c->eq_saida_ativos & (1U << i))
            molhado = dsp_biquad_processar(&c->filtros[i+1], &e->filtros[i+1], molhado);
    molhado = dsp_biquad_processar(&c->filtros[4], &e->filtros[4], molhado);
    float y = (seco + (molhado-seco)*c->mistura)*c->volume*g;
    const float teto = TETO_PCM24*(1.0f/8388608.0f);
    *limitou = !isfinite(y) || y > teto || y < -teto;
    if (!isfinite(y)) y = 0;
    if (y > teto) y = teto;
    if (y < -teto) y = -teto;
    int32_t pcm = (int32_t)(y*8388608.0f + (y >= 0 ? .5f : -.5f));
    if (pcm > TETO_PCM24) pcm = TETO_PCM24;
    if (pcm < -TETO_PCM24) pcm = -TETO_PCM24;
    return pcm;
}

void personalizado_motor_iniciar(personalizado_motor_t *e, const personalizado_config_t *c)
{
    memset(e, 0, sizeof(*e));
    personalizado_cadeia_iniciar(&e->atual, c);
}

void personalizado_motor_configurar(personalizado_motor_t *e, const personalizado_config_t *c)
{
    if (e->transicao != 0) { e->pendente = *c; e->tem_pendente = true; return; }
    if (memcmp(&e->atual.config.p, &c->p, sizeof(c->p)) == 0) return;
    personalizado_cadeia_iniciar(&e->destino, c);
    e->transicao = 1;
}

int32_t PEDAL_DSP_IRAM personalizado_motor_processar(personalizado_motor_t *e, int32_t entrada,
                                      bool *saturou, bool *limitou)
{
    int32_t a = personalizado_cadeia_processar(&e->atual, entrada, saturou, limitou);
    if (e->transicao == 0) return a;
    bool s, l;
    const int32_t b = personalizado_cadeia_processar(&e->destino, entrada, &s, &l);
    *saturou |= s; *limitou |= l;
    a += (int32_t)(((int64_t)b-a)*e->transicao/FADE_AMOSTRAS);
    if (++e->transicao > FADE_AMOSTRAS) {
        e->atual = e->destino;
        e->transicao = 0;
        if (e->tem_pendente) {
            e->tem_pendente = false;
            personalizado_motor_configurar(e, &e->pendente);
        }
    }
    return a;
}
