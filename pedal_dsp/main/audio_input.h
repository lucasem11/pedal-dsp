#pragma once
#include <stdint.h>

#define AUDIO_ENTRADA_TAXA_HZ 48000U
#define AUDIO_ENTRADA_GANHO_PERMIL 500U

/* PCM1808 sem os ceramicos do antigo RC de LIN/RIN.
 * Ganho fixo 0,5; sem inversa de 203 Hz, passa-baixas de 9 kHz ou estado.
 * Entrada/saida: PCM24 signed no MSB do slot I2S de 32 bits.
 */
int32_t audio_entrada_processar(int32_t entrada_slot);
