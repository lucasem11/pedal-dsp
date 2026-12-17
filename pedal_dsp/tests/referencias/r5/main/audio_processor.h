#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "audio_control.h"

#define AUDIO_SAMPLE_RATE_HZ 48000U

typedef struct {
    int32_t limite_atual;
    int32_t limite_alvo;
    int32_t passo_limite;
    int32_t mistura_atual_q15;
    int32_t mistura_alvo_q15;
    int32_t mistura_ganho_atual_q15;
    int32_t mistura_ganho_alvo_q15;
    int32_t ganho_atual_q20;
    int32_t ganho_alvo_q20;
    int32_t passo_ganho;
    int32_t nivel_atual;
    int32_t nivel_alvo;
    int32_t passo_nivel;
} audio_processador_t;

void audio_processador_inicializar(audio_processador_t *estado,
                                   const audio_parametros_t *parametros);
void audio_processador_atualizar_parametros(audio_processador_t *estado,
                                           const audio_parametros_t *parametros);
/* Audio JA compensado, PCM24 alinhado ao MSB. Bypass estabilizado e exato.
 * cortou indica corte intencional do efeito, nao overflow/erro do DAC. */
int32_t audio_processador_processar_amostra(audio_processador_t *estado,
                                          int32_t entrada_slot, bool *cortou);
