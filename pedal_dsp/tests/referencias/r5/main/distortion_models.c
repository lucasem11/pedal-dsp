#include "distortion_models.h"

int32_t distorcao_hard_clip(int32_t entrada, int32_t limite, bool *cortou)
{
    *cortou = entrada > limite || entrada < -limite;
    if (entrada > limite) return limite;
    if (entrada < -limite) return -limite;
    return entrada;
}

int32_t distorcao_hard_clip_ganho(int32_t entrada, int32_t limite,
                                 int32_t ganho_q20, int32_t nivel_maximo,
                                 bool *cortou)
{
    const int32_t limitada = distorcao_hard_clip(entrada, limite, cortou);
    const int64_t produto = (int64_t)limitada * ganho_q20;
    const int64_t modulo = produto < 0 ? -produto : produto;
    /* Arredondamento simetrico, sem divisao por amostra. */
    int64_t saida = (modulo + (1LL << (DISTORCAO_GANHO_BITS - 1U))) >>
                    DISTORCAO_GANHO_BITS;
    /* Tambem protege durante rampas simultaneas de corte, ganho e nivel. */
    if (saida > nivel_maximo) saida = nivel_maximo;
    return produto < 0 ? -(int32_t)saida : (int32_t)saida;
}
