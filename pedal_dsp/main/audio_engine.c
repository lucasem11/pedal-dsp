/* PCM1808 LIN sem RC antigo -> ganho fixo 0,5 -> efeito -> PCM5102A L/R. */
#include "audio_engine.h"
#include <stdint.h>
#include <string.h>
#include "audio_input.h"
#include "audio_control.h"
#include "effect_engine.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define AUDIO_CPU 1
#define AUDIO_PRIORIDADE 20U
#define AUDIO_PILHA_BYTES 6144U

/* Pinagem fixa da PCB. */
#define I2S_GPIO_MCLK GPIO_NUM_0
#define I2S_GPIO_BCK GPIO_NUM_27
#define I2S_GPIO_LRCK GPIO_NUM_26
#define I2S_GPIO_ADC_DOUT GPIO_NUM_34
#define I2S_GPIO_DAC_DIN GPIO_NUM_25
#define DAC_GPIO_XSMT GPIO_NUM_33
#define I2S_QUADROS_POR_BLOCO 48U
#define I2S_DESCRITORES_DMA 6U
#define I2S_TIMEOUT_MS 100U
#define BLOCOS_ANTES_DE_LIBERAR_DAC 8U

_Static_assert(AUDIO_SAMPLE_RATE_HZ == AUDIO_ENTRADA_TAXA_HZ,
               "o caminho de entrada usa 48 kHz");

typedef struct {
    int32_t esquerdo;
    int32_t direito;
} quadro_i2s_t;
_Static_assert(sizeof(quadro_i2s_t) == 8U, "I2S usa dois slots de 32 bits");

static const char *TAG = "audio";
static DRAM_ATTR quadro_i2s_t bloco_rx[I2S_QUADROS_POR_BLOCO];
static DRAM_ATTR quadro_i2s_t bloco_tx[I2S_QUADROS_POR_BLOCO];
static DRAM_ATTR uint32_t total_entrada, total_saida, total_dma_tx;
static DRAM_ATTR uint32_t total_falhas_rx, total_falhas_tx, total_fila_tx_overflow;
static DRAM_ATTR uint32_t pico_entrada_intervalo, pico_saida_intervalo;
static DRAM_ATTR uint32_t total_amostras_cortadas;
static DRAM_ATTR uint32_t total_limites_custom, dsp_max_us;
static DRAM_ATTR uint32_t total_dsp_us, total_blocos_dsp, total_blocos_lentos;
static DRAM_ATTR motor_efeitos_t processador; /* Estado reservado, fora da pilha. */
static DRAM_ATTR bool audio_pronto, audio_ativo, reproducao_liberada;
static DRAM_ATTR bool pausa_solicitada, audio_pausado;
static i2s_chan_handle_t canal_tx, canal_rx;
static TaskHandle_t tarefa_audio_handle;

static void atualizar_pico(uint32_t *destino, uint32_t valor)
{
    uint32_t pico = __atomic_load_n(destino, __ATOMIC_RELAXED);
    while (valor > pico && !__atomic_compare_exchange_n(
        destino, &pico, valor, true, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {}
}

static uint32_t modulo_pcm24(int32_t slot)
{
    const int32_t amostra = slot / 256;
    return amostra < 0 ? (uint32_t)-(int64_t)amostra : (uint32_t)amostra;
}

static bool IRAM_ATTR ao_overflow_rx(i2s_chan_handle_t canal,
                                     i2s_event_data_t *evento, void *contexto)
{
    (void)canal; (void)evento; (void)contexto;
    __atomic_fetch_add(&total_falhas_rx, 1U, __ATOMIC_RELAXED);
    return false;
}

static bool IRAM_ATTR ao_overflow_tx(i2s_chan_handle_t canal,
                                     i2s_event_data_t *evento, void *contexto)
{
    (void)canal; (void)evento; (void)contexto;
    __atomic_fetch_add(&total_fila_tx_overflow, 1U, __ATOMIC_RELAXED);
    return false;
}

static bool IRAM_ATTR ao_enviar_tx(i2s_chan_handle_t canal,
                                  i2s_event_data_t *evento, void *contexto)
{
    (void)canal; (void)contexto;
    __atomic_fetch_add(&total_dma_tx,
        (uint32_t)(evento->size / sizeof(quadro_i2s_t)), __ATOMIC_RELAXED);
    return false;
}

static void configurar_i2s(void)
{
    i2s_chan_config_t canais = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    canais.dma_desc_num = I2S_DESCRITORES_DMA;
    canais.dma_frame_num = I2S_QUADROS_POR_BLOCO;
    canais.auto_clear_after_cb = true;
    canais.auto_clear_before_cb = false;
    ESP_ERROR_CHECK(i2s_new_channel(&canais, &canal_tx, &canal_rx));
    i2s_std_config_t padrao = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(AUDIO_SAMPLE_RATE_HZ),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
            I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_MCLK, .bclk = I2S_GPIO_BCK, .ws = I2S_GPIO_LRCK,
            .dout = I2S_GPIO_DAC_DIN, .din = I2S_GPIO_ADC_DOUT,
            .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
        },
    };
    padrao.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    padrao.slot_cfg.slot_bit_width = I2S_SLOT_BIT_WIDTH_32BIT;
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(canal_tx, &padrao));
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(canal_rx, &padrao));
    const i2s_event_callbacks_t rx = { .on_recv_q_ovf = ao_overflow_rx };
    const i2s_event_callbacks_t tx = {
        .on_sent = ao_enviar_tx, .on_send_q_ovf = ao_overflow_tx,
    };
    ESP_ERROR_CHECK(i2s_channel_register_event_callback(canal_rx, &rx, NULL));
    ESP_ERROR_CHECK(i2s_channel_register_event_callback(canal_tx, &tx, NULL));
}

static bool escrever_bloco(size_t tamanho)
{
    size_t enviados = 0;
    bool sucesso = tamanho != 0U;
    while (enviados < tamanho) {
        size_t escritos = 0;
        const esp_err_t erro = i2s_channel_write(canal_tx,
            (const uint8_t *)bloco_tx + enviados, tamanho - enviados,
            &escritos, I2S_TIMEOUT_MS);
        enviados += escritos;
        if (erro != ESP_OK || escritos == 0U) {
            __atomic_fetch_add(&total_falhas_tx, 1U, __ATOMIC_RELAXED);
            sucesso = false;
            break;
        }
    }
    __atomic_fetch_add(&total_saida,
        (uint32_t)(enviados / sizeof(quadro_i2s_t)), __ATOMIC_RELAXED);
    return sucesso && enviados == tamanho;
}

static void atualizar_mute(bool sucesso, uint32_t *blocos_estaveis)
{
    if (!sucesso) {
        *blocos_estaveis = 0;
        ESP_ERROR_CHECK(gpio_set_level(DAC_GPIO_XSMT, 0));
        __atomic_store_n(&audio_ativo, false, __ATOMIC_RELEASE);
        return;
    }
    if (*blocos_estaveis < BLOCOS_ANTES_DE_LIBERAR_DAC) ++*blocos_estaveis;
    if (!__atomic_load_n(&audio_ativo, __ATOMIC_ACQUIRE) &&
        *blocos_estaveis >= BLOCOS_ANTES_DE_LIBERAR_DAC &&
        __atomic_load_n(&total_dma_tx, __ATOMIC_RELAXED) >=
            BLOCOS_ANTES_DE_LIBERAR_DAC * I2S_QUADROS_POR_BLOCO) {
        ESP_ERROR_CHECK(gpio_set_level(DAC_GPIO_XSMT, 1));
        __atomic_store_n(&audio_ativo, true, __ATOMIC_RELEASE);
    }
}

static void preencher_e_iniciar_dma(void)
{
    memset(bloco_tx, 0, sizeof(bloco_tx));
    for (uint32_t i = 0; i < I2S_DESCRITORES_DMA; ++i) {
        size_t carregados = 0;
        ESP_ERROR_CHECK(i2s_channel_preload_data(canal_tx, bloco_tx, sizeof(bloco_tx), &carregados));
        ESP_ERROR_CHECK(carregados == sizeof(bloco_tx) ? ESP_OK : ESP_ERR_NO_MEM);
    }
    ESP_ERROR_CHECK(i2s_channel_enable(canal_rx));
    ESP_ERROR_CHECK(i2s_channel_enable(canal_tx));
}

static void tarefa_audio(void *argumento)
{
    (void)argumento;
    audio_parametros_t parametros;
    audio_controle_obter(&parametros);
    motor_efeitos_inicializar(&processador, &parametros);
    configurar_i2s();
    ESP_LOGI(TAG, "%s: I2S 48 kHz, MCLK=12,288 MHz, BCK=3,072 MHz; EQ_ADC=OFF, entrada=50%%",
             PEDAL_FIRMWARE_VERSAO);
    __atomic_store_n(&audio_pronto, true, __ATOMIC_RELEASE);
    (void)ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    preencher_e_iniciar_dma();
    uint32_t blocos_estaveis = 0;
    while (true) {
        if (__atomic_load_n(&pausa_solicitada, __ATOMIC_ACQUIRE)) {
            ESP_ERROR_CHECK(gpio_set_level(DAC_GPIO_XSMT, 0));
            __atomic_store_n(&audio_ativo, false, __ATOMIC_RELEASE);
            ESP_ERROR_CHECK(i2s_channel_disable(canal_tx));
            ESP_ERROR_CHECK(i2s_channel_disable(canal_rx));
            __atomic_store_n(&audio_pausado, true, __ATOMIC_RELEASE);
            while (__atomic_load_n(&pausa_solicitada, __ATOMIC_ACQUIRE))
                (void)ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            audio_controle_obter(&parametros);
            motor_efeitos_inicializar(&processador, &parametros);
            blocos_estaveis = 0;
            preencher_e_iniciar_dma();
            __atomic_store_n(&audio_pausado, false, __ATOMIC_RELEASE);
        }
        size_t lidos = 0;
        const esp_err_t erro = i2s_channel_read(canal_rx, bloco_rx,
            sizeof(bloco_rx), &lidos, I2S_TIMEOUT_MS);
        if (erro != ESP_OK || lidos == 0U || lidos % sizeof(quadro_i2s_t) != 0U) {
            __atomic_fetch_add(&total_falhas_rx, 1U, __ATOMIC_RELAXED);
            atualizar_mute(false, &blocos_estaveis);
            continue;
        }
        const uint32_t quadros = (uint32_t)(lidos / sizeof(quadro_i2s_t));
        __atomic_fetch_add(&total_entrada, quadros, __ATOMIC_RELAXED);
        const int64_t inicio_dsp = esp_timer_get_time();
        audio_controle_obter(&parametros);
        motor_efeitos_atualizar(&processador, &parametros);
        uint32_t pico_rx = 0, pico_tx = 0, cortes = 0, limites_custom = 0;
        for (uint32_t i = 0; i < quadros; ++i) {
            const int32_t entrada = bloco_rx[i].esquerdo;
            bool cortou, limitou;
            const int32_t preparada = audio_entrada_processar(entrada);
            const int32_t saida = motor_efeitos_processar(
                &processador, preparada, &cortou, &limitou);
            bloco_tx[i].esquerdo = saida;
            bloco_tx[i].direito = saida;
            const uint32_t modulo_rx = modulo_pcm24(entrada);
            const uint32_t modulo_tx = modulo_pcm24(saida);
            if (modulo_rx > pico_rx) pico_rx = modulo_rx;
            if (modulo_tx > pico_tx) pico_tx = modulo_tx;
            cortes += cortou ? 1U : 0U;
            limites_custom += limitou ? 1U : 0U;
        }
        const uint32_t duracao_dsp = (uint32_t)(esp_timer_get_time()-inicio_dsp);
        atualizar_pico(&dsp_max_us, duracao_dsp);
        __atomic_fetch_add(&total_dsp_us, duracao_dsp, __ATOMIC_RELAXED);
        __atomic_fetch_add(&total_blocos_dsp, 1U, __ATOMIC_RELAXED);
        if (duracao_dsp > (quadros * 1000000U) / AUDIO_SAMPLE_RATE_HZ)
            __atomic_fetch_add(&total_blocos_lentos, 1U, __ATOMIC_RELAXED);
        atualizar_pico(&pico_entrada_intervalo, pico_rx);
        atualizar_pico(&pico_saida_intervalo, pico_tx);
        __atomic_fetch_add(&total_amostras_cortadas, cortes, __ATOMIC_RELAXED);
        __atomic_fetch_add(&total_limites_custom, limites_custom, __ATOMIC_RELAXED);
        atualizar_mute(escrever_bloco(lidos), &blocos_estaveis);
    }
}

esp_err_t audio_engine_iniciar(void)
{
    const gpio_config_t xsmt = {
        .pin_bit_mask = 1ULL << DAC_GPIO_XSMT, .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE, .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t erro = gpio_config(&xsmt);
    if (erro != ESP_OK) return erro;
    erro = gpio_set_level(DAC_GPIO_XSMT, 0);
    if (erro != ESP_OK) return erro;
    const BaseType_t criada = xTaskCreatePinnedToCore(tarefa_audio, "audio_cpu1",
        AUDIO_PILHA_BYTES, NULL, AUDIO_PRIORIDADE, &tarefa_audio_handle, AUDIO_CPU);
    if (criada != pdPASS) return ESP_ERR_NO_MEM;
    for (uint32_t tentativa = 0; tentativa < 300U; ++tentativa) {
        if (__atomic_load_n(&audio_pronto, __ATOMIC_ACQUIRE)) return ESP_OK;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return ESP_ERR_TIMEOUT;
}

esp_err_t audio_engine_liberar_reproducao(void)
{
    if (!__atomic_load_n(&audio_pronto, __ATOMIC_ACQUIRE) ||
        tarefa_audio_handle == NULL) return ESP_ERR_INVALID_STATE;
    bool esperado = false;
    if (!__atomic_compare_exchange_n(&reproducao_liberada, &esperado, true,
        false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return ESP_ERR_INVALID_STATE;
    xTaskNotifyGive(tarefa_audio_handle);
    return ESP_OK;
}

esp_err_t audio_engine_pausar_armazenamento(void)
{
    if (!__atomic_load_n(&reproducao_liberada, __ATOMIC_ACQUIRE)) return ESP_ERR_INVALID_STATE;
    bool esperado = false;
    if (!__atomic_compare_exchange_n(&pausa_solicitada,&esperado,true,false,
                                     __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) return ESP_ERR_INVALID_STATE;
    for (unsigned i=0; i<200; ++i) {
        if (__atomic_load_n(&audio_pausado, __ATOMIC_ACQUIRE)) return ESP_OK;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    __atomic_store_n(&pausa_solicitada,false,__ATOMIC_RELEASE);
    xTaskNotifyGive(tarefa_audio_handle);
    return ESP_ERR_TIMEOUT;
}
esp_err_t audio_engine_retomar_armazenamento(void)
{
    if (!__atomic_load_n(&audio_pausado, __ATOMIC_ACQUIRE)) return ESP_ERR_INVALID_STATE;
    __atomic_store_n(&pausa_solicitada,false,__ATOMIC_RELEASE);
    xTaskNotifyGive(tarefa_audio_handle);
    for (unsigned i=0; i<200; ++i) {
        if (!__atomic_load_n(&audio_pausado, __ATOMIC_ACQUIRE)) return ESP_OK;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return ESP_ERR_TIMEOUT;
}

void audio_engine_obter_contadores(audio_contadores_t *c)
{
    c->total_entrada = __atomic_load_n(&total_entrada, __ATOMIC_ACQUIRE);
    c->total_saida = __atomic_load_n(&total_saida, __ATOMIC_ACQUIRE);
    c->total_dma_tx = __atomic_load_n(&total_dma_tx, __ATOMIC_ACQUIRE);
    c->total_falhas_rx = __atomic_load_n(&total_falhas_rx, __ATOMIC_ACQUIRE);
    c->total_falhas_tx = __atomic_load_n(&total_falhas_tx, __ATOMIC_ACQUIRE);
    c->total_fila_tx_overflow = __atomic_load_n(&total_fila_tx_overflow, __ATOMIC_ACQUIRE);
    c->pico_entrada_intervalo_pcm24 = __atomic_exchange_n(
        &pico_entrada_intervalo, 0U, __ATOMIC_ACQ_REL);
    c->pico_saida_intervalo_pcm24 = __atomic_exchange_n(
        &pico_saida_intervalo, 0U, __ATOMIC_ACQ_REL);
    c->total_saturacoes_compensacao = 0; /* Campo legado: compensacao fora do caminho. */
    c->total_amostras_cortadas = __atomic_load_n(&total_amostras_cortadas, __ATOMIC_ACQUIRE);
    c->total_limites_custom = __atomic_load_n(&total_limites_custom, __ATOMIC_ACQUIRE);
    c->dsp_max_us = __atomic_exchange_n(&dsp_max_us, 0U, __ATOMIC_ACQ_REL);
    c->total_dsp_us = __atomic_load_n(&total_dsp_us, __ATOMIC_ACQUIRE);
    c->total_blocos_dsp = __atomic_load_n(&total_blocos_dsp, __ATOMIC_ACQUIRE);
    c->total_blocos_lentos = __atomic_load_n(&total_blocos_lentos, __ATOMIC_ACQUIRE);
    c->audio_ativo = __atomic_load_n(&audio_ativo, __ATOMIC_ACQUIRE);
}
