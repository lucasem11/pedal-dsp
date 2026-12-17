#include "audio_control.h"
#include "custom_control.h"
#include "audio_engine.h"
#include "diagnostics.h"
#include "web_interface.h"
#include "settings_store.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void)
{
    audio_controle_inicializar(); /* Bypass se nao houver registro valido. */
    personalizado_controle_inicializar(); /* Coeficientes calculados no CPU0. */
    const esp_err_t armazenamento = ajustes_store_inicializar();
    if (armazenamento != ESP_OK)
        ESP_LOGW("pedal", "armazenamento indisponivel: %s", esp_err_to_name(armazenamento));
    ajustes_t salvos;
    if (ajustes_store_carregar(&salvos)) {
        personalizado_controle_atualizar(&salvos.custom);
        audio_controle_atualizar(&salvos.audio);
        ESP_LOGI("pedal", "ajustes salvos restaurados");
    }
    ESP_ERROR_CHECK(audio_engine_iniciar());
    /* Inicializa a rede antes de liberar BCK/LRCK e XSMT. */
    const esp_err_t web = web_interface_iniciar();
    if (web != ESP_OK) {
        ESP_LOGE("pedal", "Wi-Fi/web: %s; audio continua com os ajustes carregados",
                 esp_err_to_name(web));
    }
    ESP_ERROR_CHECK(audio_engine_liberar_reproducao());
    ESP_ERROR_CHECK(diagnostico_iniciar());
    ESP_LOGI("pedal", PEDAL_FIRMWARE_VERSAO " pronto");
    vTaskDelete(NULL);
}
