#include "input_monitor.h"

void entrada_monitor_zerar(entrada_monitor_t *e)
{
    *e = (entrada_monitor_t){0};
}
void entrada_monitor_observar(entrada_monitor_t *e, uint32_t pico, uint64_t agora_ms)
{
    if (pico > ENTRADA_MONITOR_FS) pico = ENTRADA_MONITOR_FS;
    if (pico > e->pico_retido) e->pico_retido = pico;
    if (pico >= ENTRADA_MONITOR_ALTO) e->alto_ate_ms = agora_ms + ENTRADA_MONITOR_RETENCAO_MS;
    if (pico >= ENTRADA_MONITOR_CRITICO) e->critico_ate_ms = agora_ms + ENTRADA_MONITOR_RETENCAO_MS;
}
entrada_monitor_status_t entrada_monitor_status(const entrada_monitor_t *e, uint64_t agora_ms)
{
    const uint64_t limite = agora_ms < e->critico_ate_ms ? e->critico_ate_ms : e->alto_ate_ms;
    return (entrada_monitor_status_t){
        .nivel = agora_ms < e->critico_ate_ms ? 2U : agora_ms < e->alto_ate_ms ? 1U : 0U,
        .pico_retido = e->pico_retido,
        .restante_s = agora_ms < limite ? (uint32_t)((limite-agora_ms+999U)/1000U) : 0U,
    };
}
