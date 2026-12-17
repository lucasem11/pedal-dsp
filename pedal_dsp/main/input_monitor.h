#pragma once
#include <stdint.h>

#define ENTRADA_MONITOR_FS 8388608U
#define ENTRADA_MONITOR_ALTO 7549748U /* ceil(90% FS) */
#define ENTRADA_MONITOR_CRITICO 8220836U /* ceil(98% FS) */
#define ENTRADA_MONITOR_RETENCAO_MS 10000U

typedef struct {
    uint32_t pico_retido;
    uint64_t alto_ate_ms, critico_ate_ms;
} entrada_monitor_t;
typedef struct {
    uint32_t nivel; /* 0 normal, 1 alto, 2 perto da escala completa. */
    uint32_t pico_retido, restante_s;
} entrada_monitor_status_t;

/* Usado somente no CPU0, com os picos RX ja publicados pelo audio. */
void entrada_monitor_zerar(entrada_monitor_t *e);
void entrada_monitor_observar(entrada_monitor_t *e, uint32_t pico, uint64_t agora_ms);
entrada_monitor_status_t entrada_monitor_status(const entrada_monitor_t *e, uint64_t agora_ms);
