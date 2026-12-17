/* Simula armazenamento duravel separado do buffer aguardando commit. */
#include "nvs.h"
#include "nvs_flash.h"
#include <string.h>
static unsigned char durable[256], pending[256];
static size_t durable_size, pending_size;
static int fault, writes, commits;
void fake_nvs_reset(void) { durable_size=pending_size=0; fault=writes=commits=0; }
void fake_nvs_fault(int value) { fault=value; }
int fake_nvs_writes(void) { return writes; }
int fake_nvs_commits(void) { return commits; }
void fake_nvs_corrupt(void) { durable[30] ^= 1; }
esp_err_t nvs_flash_init(void) { pending_size=0; return fault==1 ? ESP_FAIL : ESP_OK; }
esp_err_t nvs_open(const char *name, int mode, nvs_handle_t *h)
{
    if (strcmp(name,"pedal") || fault==2) return ESP_FAIL;
    if (mode==NVS_READONLY && !durable_size) return ESP_ERR_NVS_NOT_FOUND;
    *h=1; return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t h, const char *key, void *data, size_t *n)
{
    (void)h;
    if (strcmp(key,"config")) return ESP_FAIL;
    if (*n < durable_size) return ESP_ERR_NVS_INVALID_LENGTH;
    memcpy(data,durable,durable_size); *n=durable_size; return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t h, const char *key, const void *data, size_t n)
{
    (void)h;
    if (strcmp(key,"config") || n>sizeof(pending) || fault==3) return ESP_FAIL;
    memcpy(pending,data,n); pending_size=n; ++writes; return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h)
{
    (void)h; ++commits;
    if (fault==4) return ESP_FAIL;
    memcpy(durable,pending,pending_size); durable_size=pending_size; return ESP_OK;
}
void nvs_close(nvs_handle_t h) { (void)h; }
