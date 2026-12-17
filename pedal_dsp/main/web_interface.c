#include "web_interface.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "audio_control.h"
#include "audio_engine.h"
#include "audio_input.h"
#include "control_protocol.h"
#include "custom_control.h"
#include "diagnostics.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "settings_store.h"

#define WIFI_SSID "Pedal-DSP"
#define WIFI_SENHA "pedaldsp"
#define WIFI_CANAL 6
#define WIFI_MAX_CLIENTES 2
static const char *TAG = "web";
static httpd_handle_t servidor;

extern const unsigned char pagina_inicio[] asm("_binary_index_html_start");
extern const unsigned char pagina_fim[] asm("_binary_index_html_end");
extern const unsigned char eq_inicio[] asm("_binary_eq_response_js_start");
extern const unsigned char eq_fim[] asm("_binary_eq_response_js_end");
extern const unsigned char sliders_inicio[] asm("_binary_mobile_sliders_js_start");
extern const unsigned char sliders_fim[] asm("_binary_mobile_sliders_js_end");
extern const unsigned char skin_inicio[] asm("_binary_skin_css_start");
extern const unsigned char skin_fim[] asm("_binary_skin_css_end");
extern const unsigned char carbon_inicio[] asm("_binary_skin_carbon_css_start");
extern const unsigned char carbon_fim[] asm("_binary_skin_carbon_css_end");
extern const unsigned char silver_inicio[] asm("_binary_skin_silver_css_start");
extern const unsigned char silver_fim[] asm("_binary_skin_silver_css_end");

static esp_err_t script_get(httpd_req_t *req)
{
    const struct {
        const char *uri, *tipo;
        const unsigned char *inicio, *fim;
    } arquivos[] = {
        {"/eq.js", "application/javascript", eq_inicio, eq_fim},
        {"/sliders.js", "application/javascript", sliders_inicio, sliders_fim},
        {"/skin.css", "text/css", skin_inicio, skin_fim},
        {"/skin-carbon.css", "text/css", carbon_inicio, carbon_fim},
        {"/skin-silver.css", "text/css", silver_inicio, silver_fim},
    };
    const size_t caminho = strcspn(req->uri, "?");
    for (size_t i=0; i<sizeof(arquivos)/sizeof(arquivos[0]); ++i) {
        if (strlen(arquivos[i].uri) != caminho || strncmp(req->uri,arquivos[i].uri,caminho)) continue;
        httpd_resp_set_type(req, arquivos[i].tipo);
        httpd_resp_set_hdr(req, "Cache-Control", "no-store");
        return httpd_resp_send(req, (const char *)arquivos[i].inicio,
                               (ssize_t)(arquivos[i].fim-arquivos[i].inicio-1));
    }
    return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "arquivo inexistente");
}

static esp_err_t pagina_get(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, (const char *)pagina_inicio,
                           (ssize_t)(pagina_fim - pagina_inicio - 1));
}

/* Le apenas o resumo de diagnostico publicado no CPU0, nunca os buffers I2S. */
static esp_err_t status_get(httpd_req_t *req)
{
    diagnostico_audio_t d;
    audio_parametros_t p;
    diagnostico_obter(&d);
    audio_controle_obter(&p);
    personalizado_parametros_t custom;
    personalizado_controle_obter(&custom);
    const ajustes_t atuais = {.audio = p, .custom = custom};
    char custom_json[512];
    if (personalizado_formatar_json(custom_json, sizeof(custom_json), &custom) < 0)
        return httpd_resp_send_500(req);
    char json[2048];
    const int n = snprintf(json, sizeof(json),
        "{\"firmware\":\"" PEDAL_FIRMWARE_VERSAO "\",\"modo\":%d"
        ",\"limiar_permil\":%" PRIu32 ",\"nivel_saida_permil\":%" PRIu32
        ",\"audio_ativo\":%s,\"armazenamento_disponivel\":%s,\"config_salva\":%s"
        ",\"compensacao_adc_ativa\":false,\"ganho_entrada_permil\":%u"
        ",\"entrada_alerta\":%" PRIu32 ",\"entrada_pico_retido\":%" PRIu32
        ",\"entrada_alerta_restante_s\":%" PRIu32
        ",\"entrada_hz\":%" PRIu32 ",\"saida_hz\":%" PRIu32 ",\"dma_hz\":%" PRIu32
        ",\"pico_rx_pcm24\":%" PRIu32 ",\"pico_tx_pcm24\":%" PRIu32
        ",\"falhas_rx\":%" PRIu32 ",\"falhas_tx\":%" PRIu32
        ",\"fila_tx_overflow\":%" PRIu32 ",\"saturacoes_eq\":%" PRIu32
        ",\"amostras_cortadas\":%" PRIu32 ",\"heap_livre\":%" PRIu32
        ",\"heap_minimo\":%" PRIu32 ",\"uptime_s\":%" PRIu32
        ",\"limites_custom\":%" PRIu32 ",\"dsp_max_us\":%" PRIu32
        ",\"dsp_media_us\":%" PRIu32 ",\"blocos_lentos\":%" PRIu32
        ",\"personalizado\":%s}",
        (int)p.modo, p.limiar_permil, p.nivel_saida_permil,
        d.audio_ativo ? "true" : "false",
        ajustes_store_disponivel() ? "true" : "false",
        ajustes_store_em_dia(&atuais) ? "true" : "false",
        (unsigned)AUDIO_ENTRADA_GANHO_PERMIL,
        d.entrada.nivel, d.entrada.pico_retido, d.entrada.restante_s,
        d.entrada_hz, d.saida_hz, d.dma_hz, d.pico_entrada_pcm24, d.pico_saida_pcm24,
        d.falhas_rx_total, d.falhas_tx_total, d.fila_tx_overflow_total,
        d.saturacoes_compensacao_total, d.amostras_cortadas_total,
        esp_get_free_heap_size(), esp_get_minimum_free_heap_size(),
        (uint32_t)(esp_timer_get_time() / 1000000), d.limites_custom_total,
        d.dsp_max_us, d.dsp_media_us, d.blocos_lentos_total, custom_json);
    if (n < 0 || (size_t)n >= sizeof(json)) return httpd_resp_send_500(req);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, json, n);
}

static esp_err_t configuracao_post(httpd_req_t *req)
{
    char corpo[96];
    if (req->content_len == 0 || req->content_len >= sizeof(corpo)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "configuracao invalida");
        return ESP_FAIL; /* Corpo nao consumido: fecha a conexao. */
    }
    size_t recebidos = 0;
    while (recebidos < req->content_len) {
        const int n = httpd_req_recv(req, corpo + recebidos,
                                     req->content_len - recebidos);
        if (n <= 0) {
            httpd_resp_send_err(req, HTTPD_408_REQ_TIMEOUT, "recepcao interrompida");
            return ESP_FAIL;
        }
        recebidos += (size_t)n;
    }
    audio_parametros_t p;
    if (!controle_decodificar_formulario(corpo, recebidos, &p) ||
        !audio_controle_atualizar(&p)) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                   "use modo 0/1/2/3, limiar 1..1000, nivel 0..800");
    }
    return status_get(req);
}

static esp_err_t personalizado_post(httpd_req_t *req)
{
    char corpo[512];
    if (req->content_len == 0 || req->content_len >= sizeof(corpo)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "ajustes invalidos");
        return ESP_FAIL;
    }
    size_t recebidos = 0;
    while (recebidos < req->content_len) {
        const int n = httpd_req_recv(req, corpo+recebidos, req->content_len-recebidos);
        if (n <= 0) {
            httpd_resp_send_err(req, HTTPD_408_REQ_TIMEOUT, "recepcao interrompida");
            return ESP_FAIL;
        }
        recebidos += (size_t)n;
    }
    personalizado_parametros_t custom;
    if (!personalizado_decodificar(corpo, recebidos, &custom) ||
        !personalizado_controle_atualizar(&custom))
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "ajustes fora da faixa");
    audio_parametros_t p;
    audio_controle_obter(&p);
    p.modo = DISTORCAO_PERSONALIZADO;
    if (!audio_controle_atualizar(&p)) return httpd_resp_send_500(req);
    return status_get(req);
}

static esp_err_t salvar_post(httpd_req_t *req)
{
    if (req->content_len != 0) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "envie sem corpo");
        return ESP_FAIL;
    }
    ajustes_t atuais;
    ajustes_obter_atuais(&atuais);
    if (ajustes_store_em_dia(&atuais)) return status_get(req);
    if (!ajustes_store_disponivel())
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "memoria indisponivel");
    esp_err_t erro = audio_engine_pausar_armazenamento();
    if (erro != ESP_OK)
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "nao foi possivel pausar o audio");
    erro = ajustes_store_salvar(&atuais);
    /* Retomar mesmo se a gravacao falhar. NVS nunca e acessada pela tarefa DSP. */
    const esp_err_t retomada = audio_engine_retomar_armazenamento();
    if (erro != ESP_OK || retomada != ESP_OK) {
        ESP_LOGE(TAG, "salvar: %s; retomar audio: %s", esp_err_to_name(erro), esp_err_to_name(retomada));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "falha ao salvar ou retomar audio");
    }
    return status_get(req);
}

static esp_err_t zerar_entrada_post(httpd_req_t *req)
{
    if (req->content_len != 0) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "envie sem corpo");
        return ESP_FAIL;
    }
    diagnostico_zerar_entrada();
    return status_get(req);
}

static esp_err_t iniciar_servidor(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.core_id = 0;
    cfg.stack_size = 6144;
    cfg.max_uri_handlers = 11;
    cfg.max_open_sockets = 4;
    cfg.lru_purge_enable = true;
    cfg.recv_wait_timeout = 3;
    cfg.send_wait_timeout = 3;
    esp_err_t erro = httpd_start(&servidor, &cfg);
    if (erro != ESP_OK) return erro;
    const httpd_uri_t rotas[] = {
        { .uri = "/", .method = HTTP_GET, .handler = pagina_get },
        { .uri = "/eq.js", .method = HTTP_GET, .handler = script_get },
        { .uri = "/sliders.js", .method = HTTP_GET, .handler = script_get },
        { .uri = "/skin.css", .method = HTTP_GET, .handler = script_get },
        { .uri = "/skin-carbon.css", .method = HTTP_GET, .handler = script_get },
        { .uri = "/skin-silver.css", .method = HTTP_GET, .handler = script_get },
        { .uri = "/api/status", .method = HTTP_GET, .handler = status_get },
        { .uri = "/api/config", .method = HTTP_POST, .handler = configuracao_post },
        { .uri = "/api/personalizado", .method = HTTP_POST, .handler = personalizado_post },
        { .uri = "/api/salvar", .method = HTTP_POST, .handler = salvar_post },
        { .uri = "/api/entrada/zerar", .method = HTTP_POST, .handler = zerar_entrada_post },
    };
    for (size_t i = 0; i < sizeof(rotas) / sizeof(rotas[0]); ++i) {
        erro = httpd_register_uri_handler(servidor, &rotas[i]);
        if (erro != ESP_OK) {
            httpd_stop(servidor);
            servidor = NULL;
            return erro;
        }
    }
    return ESP_OK;
}

esp_err_t web_interface_iniciar(void)
{
    /* NVS inicializada antes do audio em app_main; nunca apaga os ajustes aqui. */
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "netif");
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG, "event loop");
    esp_netif_t *ap = esp_netif_create_default_wifi_ap();
    if (ap == NULL) return ESP_ERR_NO_MEM;
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    init.wifi_task_core_id = 0;
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init), TAG, "Wi-Fi init");
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "Wi-Fi RAM");
    wifi_config_t cfg = {
        .ap = {
            .ssid = WIFI_SSID, .password = WIFI_SENHA, .ssid_len = 0,
            .channel = WIFI_CANAL, .authmode = WIFI_AUTH_WPA2_PSK,
            .max_connection = WIFI_MAX_CLIENTES,
            .pmf_cfg = { .required = false },
        },
    };
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_AP), TAG, "modo AP");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &cfg), TAG, "config AP");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "iniciar AP");
    ESP_RETURN_ON_ERROR(iniciar_servidor(), TAG, "HTTP");
    esp_netif_ip_info_t ip;
    ESP_RETURN_ON_ERROR(esp_netif_get_ip_info(ap, &ip), TAG, "IP");
    ESP_LOGI(TAG, "rede: %s | senha: %s | http://" IPSTR,
             WIFI_SSID, WIFI_SENHA, IP2STR(&ip.ip));
    return ESP_OK;
}
