#pragma once
#include "settings_codec.h"
#include "esp_err.h"
esp_err_t ajustes_store_inicializar(void);
bool ajustes_store_carregar(ajustes_t *p);
bool ajustes_store_disponivel(void);
bool ajustes_store_em_dia(const ajustes_t *p);
/* CPU0, somente com audio pausado; nenhum acesso a NVS no DSP. */
esp_err_t ajustes_store_salvar(const ajustes_t *p);
