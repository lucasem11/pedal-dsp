#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    DISTORCAO_BYPASS = 0,
    DISTORCAO_HARD_CLIP = 1,
    DISTORCAO_HARD_CLIP_GANHO = 2,
    DISTORCAO_PERSONALIZADO = 3,
} modo_distorcao_t;

#define AUDIO_LIMIAR_MIN_PERMIL 1U
#define AUDIO_LIMIAR_MAX_PERMIL 1000U
#define AUDIO_LIMIAR_PADRAO_PERMIL 100U /* 10% da escala PCM24 */
#define AUDIO_NIVEL_SAIDA_MAX_PERMIL 800U /* Reserva 20% de amplitude no novo modo. */
#define AUDIO_NIVEL_SAIDA_PADRAO_PERMIL 800U

typedef struct {
    modo_distorcao_t modo;
    uint32_t limiar_permil;
    uint32_t nivel_saida_permil; /* Patamar do modo com ganho: 0..800 (0..80% FS). */
} audio_parametros_t;

void audio_controle_inicializar(void);
void audio_controle_obter(audio_parametros_t *parametros);
bool audio_controle_atualizar(const audio_parametros_t *parametros);
const char *audio_controle_nome_modo(modo_distorcao_t modo);

