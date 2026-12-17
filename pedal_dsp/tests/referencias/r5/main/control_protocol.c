#include "control_protocol.h"
#include <stdint.h>
#include <string.h>

bool controle_decodificar_formulario(const char *corpo, size_t tamanho,
                                     audio_parametros_t *parametros)
{
    if (corpo == NULL || parametros == NULL || tamanho == 0 || tamanho >= 96 ||
        memchr(corpo, '\0', tamanho) != NULL) return false;
    audio_parametros_t candidato = {
        .nivel_saida_permil = AUDIO_NIVEL_SAIDA_PADRAO_PERMIL,
    };
    uint32_t campos = 0;
    size_t inicio = 0;
    while (inicio < tamanho) {
        size_t igual = inicio;
        while (igual < tamanho && corpo[igual] != '=' && corpo[igual] != '&') ++igual;
        if (igual == tamanho || corpo[igual] != '=') return false;
        uint32_t campo;
        if (igual - inicio == 4 && memcmp(corpo + inicio, "modo", 4) == 0)
            campo = 1U;
        else if (igual - inicio == 13 &&
                 memcmp(corpo + inicio, "limiar_permil", 13) == 0)
            campo = 2U;
        else if (igual - inicio == 18 &&
                 memcmp(corpo + inicio, "nivel_saida_permil", 18) == 0)
            campo = 4U;
        else return false;
        if ((campos & campo) != 0U) return false;
        size_t fim = igual + 1;
        uint32_t valor = 0;
        if (fim == tamanho || corpo[fim] == '&') return false;
        while (fim < tamanho && corpo[fim] != '&') {
            const unsigned char c = (unsigned char)corpo[fim++];
            if (c < '0' || c > '9') return false;
            const uint32_t digito = c - '0';
            if (valor > (UINT32_MAX - digito) / 10U) return false;
            valor = valor * 10U + digito;
        }
        if (campo == 1U) {
            if (valor > (uint32_t)DISTORCAO_HARD_CLIP_GANHO) return false;
            candidato.modo = (modo_distorcao_t)valor;
        } else if (campo == 2U) candidato.limiar_permil = valor;
        else candidato.nivel_saida_permil = valor;
        campos |= campo;
        if (fim == tamanho) break;
        inicio = fim + 1;
        if (inicio == tamanho) return false;
    }
    if ((campos & 3U) != 3U ||
        candidato.limiar_permil < AUDIO_LIMIAR_MIN_PERMIL ||
        candidato.limiar_permil > AUDIO_LIMIAR_MAX_PERMIL ||
        candidato.nivel_saida_permil > AUDIO_NIVEL_SAIDA_MAX_PERMIL) return false;
    *parametros = candidato;
    return true;
}
