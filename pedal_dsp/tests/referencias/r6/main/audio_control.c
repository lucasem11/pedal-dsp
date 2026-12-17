#include "audio_control.h"
#include <stddef.h>

/* Uma palavra publica modo (2 bits), limiar (10) e nivel (10) juntos. */
static uint32_t configuracao_ativa;

void audio_controle_inicializar(void)
{
    const audio_parametros_t padrao = {
        .modo = DISTORCAO_BYPASS,
        .limiar_permil = AUDIO_LIMIAR_PADRAO_PERMIL,
        .nivel_saida_permil = AUDIO_NIVEL_SAIDA_PADRAO_PERMIL,
    };
    (void)audio_controle_atualizar(&padrao);
}

void audio_controle_obter(audio_parametros_t *parametros)
{
    const uint32_t valor = __atomic_load_n(&configuracao_ativa, __ATOMIC_ACQUIRE);
    parametros->modo = (modo_distorcao_t)(valor & 3U);
    parametros->limiar_permil = (valor >> 2) & 1023U;
    parametros->nivel_saida_permil = (valor >> 12) & 1023U;
}

bool audio_controle_atualizar(const audio_parametros_t *parametros)
{
    if (parametros == NULL ||
        (parametros->modo != DISTORCAO_BYPASS &&
         parametros->modo != DISTORCAO_HARD_CLIP &&
         parametros->modo != DISTORCAO_HARD_CLIP_GANHO &&
         parametros->modo != DISTORCAO_PERSONALIZADO) ||
        parametros->limiar_permil < AUDIO_LIMIAR_MIN_PERMIL ||
        parametros->limiar_permil > AUDIO_LIMIAR_MAX_PERMIL ||
        parametros->nivel_saida_permil > AUDIO_NIVEL_SAIDA_MAX_PERMIL) {
        return false;
    }
    const uint32_t valor = (parametros->nivel_saida_permil << 12) |
                           (parametros->limiar_permil << 2) |
                           (uint32_t)parametros->modo;
    __atomic_store_n(&configuracao_ativa, valor, __ATOMIC_RELEASE);
    return true;
}

const char *audio_controle_nome_modo(modo_distorcao_t modo)
{
    switch (modo) {
        case DISTORCAO_HARD_CLIP: return "hard_clip";
        case DISTORCAO_HARD_CLIP_GANHO: return "hard_clip_ganho";
        case DISTORCAO_PERSONALIZADO: return "personalizado";
        default: return "bypass";
    }
}
