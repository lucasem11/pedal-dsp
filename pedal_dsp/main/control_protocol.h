#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "audio_control.h"

/* Modo e limiar obrigatorios; nivel_saida_permil opcional (padrao 800).
 * Formulario ASCII, sem campos desconhecidos ou repetidos. */
bool controle_decodificar_formulario(const char *corpo, size_t tamanho,
                                     audio_parametros_t *parametros);
