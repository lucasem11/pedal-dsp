#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "input_monitor.h"

typedef struct {
    uint32_t entrada_hz, saida_hz, dma_hz;
    uint32_t pico_entrada_pcm24, pico_saida_pcm24;
    uint32_t falhas_rx_total, falhas_tx_total, fila_tx_overflow_total;
    uint32_t saturacoes_compensacao_total, amostras_cortadas_total;
    uint32_t limites_custom_total, dsp_max_us;
    uint32_t dsp_media_us, blocos_lentos_total;
    entrada_monitor_status_t entrada;
    bool audio_ativo;
} diagnostico_audio_t;

esp_err_t diagnostico_iniciar(void);
void diagnostico_obter(diagnostico_audio_t *diagnostico);
void diagnostico_zerar_entrada(void);
