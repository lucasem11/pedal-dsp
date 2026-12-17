#pragma once
#include "custom_effect.h"

typedef struct { personalizado_config_t config; uint32_t versao; } personalizado_publicado_t;
void personalizado_controle_inicializar(void);
/* Preparar/publicar somente no CPU de controle (CPU0). */
bool personalizado_controle_atualizar(const personalizado_parametros_t *p);
void personalizado_controle_obter(personalizado_parametros_t *p);
/* Audio nunca espera: ocupado/sem alteracao -> conserva o estado anterior. */
bool personalizado_controle_tentar_obter(uint32_t versao, personalizado_publicado_t *p);
bool personalizado_decodificar(const char *corpo, size_t tamanho, personalizado_parametros_t *p);
int personalizado_formatar_json(char *destino, size_t tamanho, const personalizado_parametros_t *p);
