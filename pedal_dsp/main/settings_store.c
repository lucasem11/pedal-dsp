#include "settings_store.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
static bool disponivel, tem_salvo;
static ajustes_t salvo;
static const char *TAG = "ajustes";
esp_err_t ajustes_store_inicializar(void)
{
    disponivel = tem_salvo = false;
    /* Falha preserva a particao para recuperacao, sem apagar namespaces. */
    esp_err_t erro = nvs_flash_init();
    if (erro != ESP_OK) return erro;
    disponivel = true;
    nvs_handle_t h;
    erro = nvs_open("pedal", NVS_READONLY, &h);
    if (erro == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (erro != ESP_OK) return erro;
    uint8_t blob[AJUSTES_BLOB_BYTES];
    size_t tamanho = sizeof(blob);
    erro = nvs_get_blob(h, "config", blob, &tamanho);
    nvs_close(h);
    if (erro == ESP_OK && ajustes_decodificar(blob,tamanho,&salvo)) tem_salvo = true;
    else if (erro != ESP_ERR_NVS_NOT_FOUND)
        ESP_LOGW(TAG, "registro incompativel/invalido: mantendo os padroes");
    return ESP_OK;
}
bool ajustes_store_disponivel(void) { return disponivel; }
bool ajustes_store_carregar(ajustes_t *p)
{
    if (!tem_salvo || !p) return false;
    *p = salvo;
    return true;
}
bool ajustes_store_em_dia(const ajustes_t *p) { return tem_salvo && ajustes_iguais(p,&salvo); }
esp_err_t ajustes_store_salvar(const ajustes_t *p)
{
    if (!disponivel) return ESP_ERR_INVALID_STATE;
    uint8_t blob[AJUSTES_BLOB_BYTES];
    if (!ajustes_codificar(p,blob,sizeof(blob))) return ESP_ERR_INVALID_ARG;
    if (ajustes_store_em_dia(p)) return ESP_OK;
    nvs_handle_t h;
    esp_err_t erro = nvs_open("pedal", NVS_READWRITE, &h);
    if (erro != ESP_OK) return erro;
    erro = nvs_set_blob(h,"config",blob,sizeof(blob));
    if (erro == ESP_OK) erro = nvs_commit(h);
    nvs_close(h);
    if (erro == ESP_OK) { salvo = *p; tem_salvo = true; }
    return erro;
}
