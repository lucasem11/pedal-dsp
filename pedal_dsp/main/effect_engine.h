#pragma once
#include "audio_processor.h"
#include "custom_control.h"

typedef struct {
    audio_processador_t aprovado;
    personalizado_motor_t personalizado;
    personalizado_publicado_t configuracao;
    int32_t mistura_custom;
    bool usar_custom;
} motor_efeitos_t;

void motor_efeitos_inicializar(motor_efeitos_t *e, const audio_parametros_t *p);
void motor_efeitos_atualizar(motor_efeitos_t *e, const audio_parametros_t *p);
int32_t motor_efeitos_processar(motor_efeitos_t *e, int32_t slot, bool *cortou, bool *limitou_custom);
