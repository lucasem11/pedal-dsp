#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#define PEDAL_FIRMWARE_VERSAO "PEDAL_R11"

typedef struct {
    uint32_t total_entrada, total_saida, total_dma_tx;
    uint32_t total_falhas_rx, total_falhas_tx, total_fila_tx_overflow;
    uint32_t pico_entrada_intervalo_pcm24, pico_saida_intervalo_pcm24;
    uint32_t total_saturacoes_compensacao, total_amostras_cortadas;
    uint32_t total_limites_custom, dsp_max_us;
    uint32_t total_dsp_us, total_blocos_dsp, total_blocos_lentos;
    bool audio_ativo;
} audio_contadores_t;

esp_err_t audio_engine_iniciar(void);
esp_err_t audio_engine_liberar_reproducao(void);
esp_err_t audio_engine_pausar_armazenamento(void);
esp_err_t audio_engine_retomar_armazenamento(void);
/* Unico consumidor das janelas de pico: tarefa de diagnostico. */
void audio_engine_obter_contadores(audio_contadores_t *contadores);
