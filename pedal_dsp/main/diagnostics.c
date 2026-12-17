#include "diagnostics.h"
#include <inttypes.h>
#include <stdio.h>
#include "audio_control.h"
#include "custom_control.h"
#include "audio_engine.h"
#include "audio_input.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static diagnostico_audio_t publicado;
static entrada_monitor_t monitor_entrada;
static portMUX_TYPE protecao = portMUX_INITIALIZER_UNLOCKED;

static uint32_t taxa(uint32_t atual, uint32_t anterior, uint64_t tempo_us)
{
    return (uint32_t)(((uint64_t)(atual - anterior) * 1000000ULL) / tempo_us);
}

static void tarefa_diagnostico(void *argumento)
{
    (void)argumento;
    audio_contadores_t anterior;
    audio_engine_obter_contadores(&anterior);
    int64_t tempo_anterior = esp_timer_get_time();
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        audio_contadores_t atual;
        audio_engine_obter_contadores(&atual);
        const int64_t agora = esp_timer_get_time();
        const uint64_t intervalo = (uint64_t)(agora - tempo_anterior);
        const uint32_t blocos_dsp = atual.total_blocos_dsp - anterior.total_blocos_dsp;
        diagnostico_audio_t d = {
            .entrada_hz = taxa(atual.total_entrada, anterior.total_entrada, intervalo),
            .saida_hz = taxa(atual.total_saida, anterior.total_saida, intervalo),
            .dma_hz = taxa(atual.total_dma_tx, anterior.total_dma_tx, intervalo),
            .pico_entrada_pcm24 = atual.pico_entrada_intervalo_pcm24,
            .pico_saida_pcm24 = atual.pico_saida_intervalo_pcm24,
            .falhas_rx_total = atual.total_falhas_rx,
            .falhas_tx_total = atual.total_falhas_tx,
            .fila_tx_overflow_total = atual.total_fila_tx_overflow,
            .saturacoes_compensacao_total = atual.total_saturacoes_compensacao,
            .amostras_cortadas_total = atual.total_amostras_cortadas,
            .limites_custom_total = atual.total_limites_custom,
            .dsp_max_us = atual.dsp_max_us,
            .dsp_media_us = blocos_dsp == 0 ? 0 :
                (atual.total_dsp_us - anterior.total_dsp_us) / blocos_dsp,
            .blocos_lentos_total = atual.total_blocos_lentos,
            .audio_ativo = atual.audio_ativo,
        };
        portENTER_CRITICAL(&protecao);
        entrada_monitor_observar(&monitor_entrada, d.pico_entrada_pcm24, (uint64_t)agora/1000U);
        d.entrada = entrada_monitor_status(&monitor_entrada, (uint64_t)agora/1000U);
        publicado = d;
        portEXIT_CRITICAL(&protecao);
        audio_parametros_t p;
        audio_controle_obter(&p);
        const uint32_t ganho_mili = p.modo == DISTORCAO_HARD_CLIP_GANHO ?
            (p.nivel_saida_permil * 1000U) / p.limiar_permil : 1000U;
        printf(PEDAL_FIRMWARE_VERSAO " | modo=%s | corte=%" PRIu32 ".%" PRIu32
               "%% FS | nivel_hard=%" PRIu32 ".%" PRIu32 "%% FS | ganho_hard=%" PRIu32
               ".%03" PRIu32 "x | RX=%" PRIu32 "/s TX=%" PRIu32 "/s DMA=%" PRIu32
               "/s | pico_RX=%" PRIu32 " pico_TX=%" PRIu32 " | XSMT=%d\n",
               audio_controle_nome_modo(p.modo), p.limiar_permil / 10U,
               p.limiar_permil % 10U, p.nivel_saida_permil / 10U,
               p.nivel_saida_permil % 10U, ganho_mili / 1000U, ganho_mili % 1000U,
               d.entrada_hz, d.saida_hz, d.dma_hz,
               d.pico_entrada_pcm24, d.pico_saida_pcm24, d.audio_ativo);
        printf("  falhas_RX=%" PRIu32 " falhas_TX=%" PRIu32 " fila_TX=%" PRIu32
               " | EQ_ADC=OFF entrada=%u%% | cortes_efeito=+%" PRIu32
               " | limites_custom=%" PRIu32 " | DSP_max=%" PRIu32 "us/bloco"
               " DSP_media=%" PRIu32 "us | blocos_lentos=%" PRIu32 "\n",
               d.falhas_rx_total, d.falhas_tx_total, d.fila_tx_overflow_total,
               (unsigned)(AUDIO_ENTRADA_GANHO_PERMIL/10U),
               atual.total_amostras_cortadas - anterior.total_amostras_cortadas,
               d.limites_custom_total, d.dsp_max_us, d.dsp_media_us,
               d.blocos_lentos_total);
        if (d.entrada.nivel != 0)
            printf("  ENTRADA_ALTA: nivel=%u pico_retido=%" PRIu32 "/8388608; reduza ganho analogico\n",
                   (unsigned)d.entrada.nivel, d.entrada.pico_retido);
        if (p.modo == DISTORCAO_PERSONALIZADO) {
            personalizado_parametros_t custom;
            personalizado_controle_obter(&custom);
            printf("  personalizado: drive=%" PRId32 "dB curva=%" PRId32
                   " estagios=%" PRId32 " volume=%" PRId32 "dB | interno=4x\n",
                   custom.drive_db, custom.curva, custom.estagios, custom.volume_db);
        }
        anterior = atual;
        tempo_anterior = agora;
    }
}

esp_err_t diagnostico_iniciar(void)
{
    return xTaskCreatePinnedToCore(tarefa_diagnostico, "diagnostico_cpu0",
        3072U, NULL, 3U, NULL, 0) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

void diagnostico_obter(diagnostico_audio_t *diagnostico)
{
    const uint64_t agora_ms = (uint64_t)esp_timer_get_time()/1000U;
    portENTER_CRITICAL(&protecao);
    *diagnostico = publicado;
    diagnostico->entrada = entrada_monitor_status(&monitor_entrada, agora_ms);
    portEXIT_CRITICAL(&protecao);
}

void diagnostico_zerar_entrada(void)
{
    portENTER_CRITICAL(&protecao);
    entrada_monitor_zerar(&monitor_entrada);
    portEXIT_CRITICAL(&protecao);
}
