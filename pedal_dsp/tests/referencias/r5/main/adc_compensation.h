#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Coeficientes calibrados para a varredura da PCB em 19/10/2026.
 * Alterar estas frequencias exige recalcular os coeficientes em .c.
 */
#define ADC_COMP_TAXA_AMOSTRAGEM_HZ    48000U
#define ADC_COMP_POLO_ANALOGICO_HZ    203U
#define ADC_COMP_PASSA_BAIXAS_HZ      9000U
#define ADC_COMP_GANHO_SAIDA_PERCENTUAL 50U

typedef struct {
    int32_t entrada_anterior;
    int32_t filtro_x1;
    int32_t filtro_x2;
    int32_t filtro_y1;
    int32_t filtro_y2;
} adc_compensacao_t;

void adc_compensacao_reiniciar(adc_compensacao_t *estado);

/* Entrada/saida: PCM24 signed alinhado ao MSB de um slot I2S de 32 bits.
 * saturou recebe true somente se a amostra corrigida exceder a escala PCM24.
 * O estado do filtro tem faixa maior que a saida e nao e recortado em PCM24.
 */
int32_t adc_compensacao_processar(adc_compensacao_t *estado,
                                 int32_t entrada_slot,
                                 bool *saturou);
