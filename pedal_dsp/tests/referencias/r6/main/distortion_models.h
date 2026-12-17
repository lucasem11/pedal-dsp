#pragma once

#include <stdbool.h>
#include <stdint.h>

#define DISTORCAO_GANHO_BITS 20U

/* Funcoes puras sobre PCM24 sem alinhamento. Parametros ja validados. */
int32_t distorcao_hard_clip(int32_t entrada, int32_t limite, bool *cortou);
int32_t distorcao_hard_clip_ganho(int32_t entrada, int32_t limite,
                                 int32_t ganho_q20, int32_t nivel_maximo,
                                 bool *cortou);
