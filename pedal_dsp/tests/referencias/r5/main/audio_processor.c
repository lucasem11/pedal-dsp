#include "audio_processor.h"
#include "distortion_models.h"

#define PCM24_MAXIMO 8388607
#define MISTURA_TOTAL_Q15 32768
#define RAMPA_MODO_AMOSTRAS (AUDIO_SAMPLE_RATE_HZ / 200U) /* 5 ms */
#define RAMPA_LIMIAR_AMOSTRAS (AUDIO_SAMPLE_RATE_HZ / 100U) /* 10 ms */
#define PASSO_MISTURA ((MISTURA_TOTAL_Q15 + RAMPA_MODO_AMOSTRAS - 1U) / RAMPA_MODO_AMOSTRAS)

static int32_t limite_pcm24(uint32_t limiar_permil)
{
    return (int32_t)(((int64_t)PCM24_MAXIMO * limiar_permil) / 1000);
}

static int32_t ganho_q20(int32_t nivel, int32_t limite)
{
    /* Divisao apenas ao mudar parametros, nunca no processamento de amostras. */
    return (int32_t)((((int64_t)nivel << DISTORCAO_GANHO_BITS) + limite / 2) /
                     limite);
}

static int32_t passo_rampa(int32_t atual, int32_t alvo)
{
    const int32_t diferenca = alvo - atual;
    const uint32_t distancia = diferenca < 0 ? (uint32_t)-diferenca :
                                               (uint32_t)diferenca;
    const int32_t passo = (int32_t)(
        (distancia + RAMPA_LIMIAR_AMOSTRAS - 1U) / RAMPA_LIMIAR_AMOSTRAS);
    return passo > 0 ? passo : 1;
}

static int32_t misturar(int32_t primeiro, int32_t segundo, int32_t mistura_q15)
{
    if (mistura_q15 == 0) return primeiro;
    if (mistura_q15 == MISTURA_TOTAL_Q15) return segundo;
    return primeiro + (int32_t)(
        ((int64_t)(segundo - primeiro) * mistura_q15) / MISTURA_TOTAL_Q15);
}

static int32_t aproximar(int32_t atual, int32_t alvo, int32_t passo)
{
    if (atual < alvo) {
        const int32_t proximo = atual + passo;
        return proximo > alvo ? alvo : proximo;
    }
    if (atual > alvo) {
        const int32_t proximo = atual - passo;
        return proximo < alvo ? alvo : proximo;
    }
    return atual;
}

void audio_processador_inicializar(audio_processador_t *estado,
                                   const audio_parametros_t *parametros)
{
    estado->limite_atual = limite_pcm24(parametros->limiar_permil);
    estado->limite_alvo = estado->limite_atual;
    estado->passo_limite = 1;
    estado->mistura_atual_q15 = parametros->modo != DISTORCAO_BYPASS ?
                                MISTURA_TOTAL_Q15 : 0;
    estado->mistura_alvo_q15 = estado->mistura_atual_q15;
    estado->mistura_ganho_atual_q15 =
        parametros->modo == DISTORCAO_HARD_CLIP_GANHO ? MISTURA_TOTAL_Q15 : 0;
    estado->mistura_ganho_alvo_q15 = estado->mistura_ganho_atual_q15;
    estado->nivel_atual = limite_pcm24(parametros->nivel_saida_permil);
    estado->nivel_alvo = estado->nivel_atual;
    estado->passo_nivel = 1;
    estado->ganho_atual_q20 = ganho_q20(estado->nivel_atual, estado->limite_atual);
    estado->ganho_alvo_q20 = estado->ganho_atual_q20;
    estado->passo_ganho = 1;
}

void audio_processador_atualizar_parametros(audio_processador_t *estado,
                                           const audio_parametros_t *parametros)
{
    const int32_t novo_limite = limite_pcm24(parametros->limiar_permil);
    const int32_t novo_nivel = limite_pcm24(parametros->nivel_saida_permil);
    if (novo_limite != estado->limite_alvo || novo_nivel != estado->nivel_alvo) {
        estado->ganho_alvo_q20 = ganho_q20(novo_nivel, novo_limite);
        estado->passo_ganho = passo_rampa(estado->ganho_atual_q20,
                                         estado->ganho_alvo_q20);
    }
    if (novo_limite != estado->limite_alvo) {
        estado->passo_limite = passo_rampa(estado->limite_atual, novo_limite);
        estado->limite_alvo = novo_limite;
    }
    if (novo_nivel != estado->nivel_alvo) {
        estado->passo_nivel = passo_rampa(estado->nivel_atual, novo_nivel);
        estado->nivel_alvo = novo_nivel;
    }
    estado->mistura_alvo_q15 = parametros->modo != DISTORCAO_BYPASS ?
                               MISTURA_TOTAL_Q15 : 0;
    /* Ao sair para bypass, mantem o modelo durante a mistura de saida. */
    if (parametros->modo != DISTORCAO_BYPASS) {
        estado->mistura_ganho_alvo_q15 =
            parametros->modo == DISTORCAO_HARD_CLIP_GANHO ? MISTURA_TOTAL_Q15 : 0;
        /* Escolhe o modelo inaudivel antes de iniciar o fade a partir do bypass. */
        if (estado->mistura_atual_q15 == 0) {
            estado->mistura_ganho_atual_q15 = estado->mistura_ganho_alvo_q15;
        }
    }
}

int32_t audio_processador_processar_amostra(audio_processador_t *estado,
                                          int32_t entrada_slot, bool *cortou)
{
    estado->limite_atual = aproximar(estado->limite_atual,
                                      estado->limite_alvo, estado->passo_limite);
    estado->mistura_atual_q15 = aproximar(estado->mistura_atual_q15,
        estado->mistura_alvo_q15, (int32_t)PASSO_MISTURA);
    estado->mistura_ganho_atual_q15 = aproximar(estado->mistura_ganho_atual_q15,
        estado->mistura_ganho_alvo_q15, (int32_t)PASSO_MISTURA);
    estado->ganho_atual_q20 = aproximar(estado->ganho_atual_q20,
        estado->ganho_alvo_q20, estado->passo_ganho);
    estado->nivel_atual = aproximar(estado->nivel_atual,
        estado->nivel_alvo, estado->passo_nivel);
    *cortou = false;
    if (estado->mistura_atual_q15 == 0) return entrada_slot;

    const int32_t entrada = entrada_slot / 256;
    int32_t original = 0, com_ganho = 0;
    bool corte_original = false, corte_ganho = false;
    if (estado->mistura_ganho_atual_q15 < MISTURA_TOTAL_Q15) {
        original = distorcao_hard_clip(entrada, estado->limite_atual,
                                       &corte_original);
    }
    if (estado->mistura_ganho_atual_q15 > 0) {
        com_ganho = distorcao_hard_clip_ganho(entrada, estado->limite_atual,
            estado->ganho_atual_q20, estado->nivel_atual, &corte_ganho);
    }
    *cortou = corte_original || corte_ganho;
    const int32_t efeito = misturar(original, com_ganho,
                                    estado->mistura_ganho_atual_q15);
    const int32_t saida = misturar(entrada, efeito, estado->mistura_atual_q15);
    return saida * 256;
}
