#include "effect_engine.h"
#include <string.h>

#define MISTURA_TOTAL 32768
#define MISTURA_PASSO 137 /* ~5 ms a 48 kHz. */

void motor_efeitos_inicializar(motor_efeitos_t *e, const audio_parametros_t *p)
{
    memset(e, 0, sizeof(*e));
    audio_parametros_t antigo = *p;
    if (antigo.modo == DISTORCAO_PERSONALIZADO) antigo.modo = DISTORCAO_BYPASS;
    audio_processador_inicializar(&e->aprovado, &antigo);
    /* Inicializacao antes de liberar I2S; controle inicializado pelo app_main. */
    while (!personalizado_controle_tentar_obter(0, &e->configuracao)) {}
    personalizado_motor_iniciar(&e->personalizado, &e->configuracao.config);
    e->usar_custom = p->modo == DISTORCAO_PERSONALIZADO;
    e->mistura_custom = e->usar_custom ? MISTURA_TOTAL : 0;
}

void motor_efeitos_atualizar(motor_efeitos_t *e, const audio_parametros_t *p)
{
    e->usar_custom = p->modo == DISTORCAO_PERSONALIZADO;
    if (!e->usar_custom) audio_processador_atualizar_parametros(&e->aprovado, p);
    if (e->usar_custom || e->mistura_custom > 0) {
        const bool mudou = personalizado_controle_tentar_obter(e->configuracao.versao, &e->configuracao);
        if (e->usar_custom && e->mistura_custom == 0)
            personalizado_motor_iniciar(&e->personalizado, &e->configuracao.config);
        else if (mudou)
            personalizado_motor_configurar(&e->personalizado, &e->configuracao.config);
    }
}

int32_t PEDAL_DSP_IRAM motor_efeitos_processar(motor_efeitos_t *e, int32_t slot, bool *cortou, bool *limitou_custom)
{
    *limitou_custom = false;
    if (!e->usar_custom && e->mistura_custom == 0)
        return audio_processador_processar_amostra(&e->aprovado, slot, cortou);
    if (e->usar_custom) {
        e->mistura_custom += MISTURA_PASSO;
        if (e->mistura_custom > MISTURA_TOTAL) e->mistura_custom = MISTURA_TOTAL;
    } else {
        e->mistura_custom -= MISTURA_PASSO;
        if (e->mistura_custom < 0) e->mistura_custom = 0;
    }
    int32_t antigo = 0, novo = 0;
    bool corte_antigo = false, corte_novo = false;
    if (e->mistura_custom < MISTURA_TOTAL)
        antigo = audio_processador_processar_amostra(&e->aprovado, slot, &corte_antigo)/256;
    if (e->mistura_custom > 0)
        novo = personalizado_motor_processar(&e->personalizado, slot/256, &corte_novo, limitou_custom);
    *cortou = corte_antigo || corte_novo;
    /* Personalizado estabilizado: evita multiplicacao/divisao de 64 bits
       para uma mistura que ja seria exatamente 100% do novo caminho. */
    if (e->mistura_custom == MISTURA_TOTAL) return novo*256;
    return (antigo+(int32_t)(((int64_t)novo-antigo)*e->mistura_custom/MISTURA_TOTAL))*256;
}
