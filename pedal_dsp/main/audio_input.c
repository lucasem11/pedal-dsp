#include "audio_input.h"

_Static_assert(AUDIO_ENTRADA_GANHO_PERMIL == 500U,
               "a implementacao usa ganho fixo de metade da amplitude");

int32_t audio_entrada_processar(int32_t entrada_slot)
{
    /* Ignora padding I2S; divisao signed tem comportamento definido em C. */
    const int32_t pcm24 = entrada_slot / 256;
    /* Arredonda metade afastando de zero nos empates, simetricamente.
     * PCM24 cabe em +/-8388608: soma e multiplicacao nao estouram int32.
     */
    const int32_t metade = pcm24 >= 0 ? (pcm24+1)/2 : (pcm24-1)/2;
    return metade*256;
}
