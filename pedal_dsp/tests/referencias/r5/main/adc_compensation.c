#include "adc_compensation.h"

#define PCM24_MAXIMO  8388607
#define PCM24_MINIMO (-8388608)

_Static_assert(ADC_COMP_TAXA_AMOSTRAGEM_HZ == 48000U &&
               ADC_COMP_POLO_ANALOGICO_HZ == 203U &&
               ADC_COMP_PASSA_BAIXAS_HZ == 9000U &&
               ADC_COMP_GANHO_SAIDA_PERCENTUAL == 50U,
               "recalcule os coeficientes ao mudar a calibracao");

/* Inversa FIR de um polo: a=exp(-2*pi*203/48000), k=a/(1-a).
 * u[n] = x[n] + k*(x[n]-x[n-1]); k em Q24.
 * A diferenca finita tem ganho limitado em Nyquist, sem polo em -1.
 */
#define INVERSA_K_Q24 623020411LL

/* Butterworth passa-baixas de 2a ordem, 9 kHz / 48 kHz, em Q28.
 * y[n] = b0*u[n]+b1*u[n-1]+b2*u[n-2]+f1*y[n-1]+f2*y[n-2].
 * Coeficientes da transformacao bilinear com pre-warp em 9 kHz.
 * A cascata com ganho final 0,5 tem ganho maximo ~15,09x em 8,1 kHz,
 * decresce acima disso e zera em Nyquist. Nao recupera o SNR perdido.
 */
#define FILTRO_B0_Q28  50115378LL
#define FILTRO_B1_Q28 100230757LL
#define FILTRO_B2_Q28  50115378LL
#define FILTRO_F1_Q28 124268980LL
#define FILTRO_F2_Q28 (-56295038LL)

static inline int64_t arredondar_q(int64_t valor, uint32_t bits)
{
    const int64_t metade = (int64_t)1 << (bits - 1U);
    const bool negativo = valor < 0;
    const int64_t magnitude = negativo ? -valor : valor;
    /* Apenas magnitude positiva e deslocada; sem divisao de 64 bits no DSP. */
    const int64_t arredondado = (magnitude + metade) >> bits;
    return negativo ? -arredondado : arredondado;
}

void adc_compensacao_reiniciar(adc_compensacao_t *estado)
{
    estado->entrada_anterior = 0;
    estado->filtro_x1 = 0;
    estado->filtro_x2 = 0;
    estado->filtro_y1 = 0;
    estado->filtro_y2 = 0;
}

int32_t adc_compensacao_processar(adc_compensacao_t *estado,
                                 int32_t entrada_slot,
                                 bool *saturou)
{
    /* Divisao evita shift de numero negativo; os 8 LSBs sao padding I2S. */
    const int32_t entrada = entrada_slot / 256;
    const int32_t diferenca = entrada - estado->entrada_anterior;
    const int32_t inversa = (int32_t)(entrada +
        arredondar_q(INVERSA_K_Q24 * diferenca, 24U));
    estado->entrada_anterior = entrada;

    /* PCM24 de entrada limita |inversa| a < 632 milhoes. Com estes
     * coeficientes, sum(|feedback|)<0,673 e a cota conservadora de estado
     * e <1,45 bilhao. Estados cabem em int32 e acumulacao em int64.
     */
    const int64_t acumulador =
        FILTRO_B0_Q28 * inversa +
        FILTRO_B1_Q28 * estado->filtro_x1 +
        FILTRO_B2_Q28 * estado->filtro_x2 +
        FILTRO_F1_Q28 * estado->filtro_y1 +
        FILTRO_F2_Q28 * estado->filtro_y2;
    const int32_t filtrada = (int32_t)arredondar_q(acumulador, 28U);
    estado->filtro_x2 = estado->filtro_x1;
    estado->filtro_x1 = inversa;
    estado->filtro_y2 = estado->filtro_y1;
    estado->filtro_y1 = filtrada;

    /* Folga de 6 dB para o primeiro ensaio; nao ha AGC nem compressor. */
    int64_t saida = arredondar_q(filtrada, 1U);
    *saturou = false;
    if (saida > PCM24_MAXIMO) {
        saida = PCM24_MAXIMO;
        *saturou = true;
    } else if (saida < PCM24_MINIMO) {
        saida = PCM24_MINIMO;
        *saturou = true;
    }

    /* Multiplicar e definido tambem para valores negativos, ao contrario
     * de deslocar um signed negativo para a esquerda em C.
     */
    return (int32_t)(saida * 256);
}
