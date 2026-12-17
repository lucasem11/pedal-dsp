#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "dsp_filters.h"

#define PERSONALIZADO_CAMPOS(X) \
    X(drive_db, 0, 80, 30) \
    X(curva, 0, 1, 0) \
    X(estagios, 1, 2, 1) \
    X(assimetria, 0, 100, 0) \
    X(aperto_hz, 20, 500, 80) \
    X(graves_db, -12, 12, 0) \
    X(medios_db, -12, 12, 0) \
    X(agudos_db, -12, 12, 0) \
    X(brilho_hz, 1500, 9000, 6000) \
    X(gate_db, -90, -20, -90) \
    X(mistura, 0, 100, 100) \
    X(volume_db, -40, 0, -12) \
    X(entrada_graves_db, -12, 12, 0) \
    X(entrada_medios_db, -12, 12, 0) \
    X(entrada_agudos_db, -12, 12, 0)

typedef struct {
#define CAMPO(nome, minimo, maximo, padrao) int32_t nome;
    PERSONALIZADO_CAMPOS(CAMPO)
#undef CAMPO
} personalizado_parametros_t;
typedef struct { const char *nome; size_t offset; int32_t minimo, maximo, padrao; } personalizado_campo_t;
extern const personalizado_campo_t personalizado_campos[];
extern const size_t personalizado_num_campos;

typedef struct {
    personalizado_parametros_t p;
    dsp_biquad_coef_t filtros[5];
    float ganho_estagio, bias, bias_zero, volume, mistura, gate_limiar;
    dsp_biquad_coef_t eq_entrada[3];
    uint32_t eq_entrada_ativos, eq_saida_ativos;
} personalizado_config_t;

typedef struct {
    personalizado_config_t config;
    dsp_biquad_estado_t filtros[5];
    float entrada_fir[13], saida_fir[49], seco[12];
    uint32_t pos_fir, pos_seco;
    float interstage, dc_x, dc_y, envelope, gate_ganho;
    bool gate_aberto;
    dsp_biquad_estado_t eq_entrada[3];
} personalizado_cadeia_t;

typedef struct {
    personalizado_cadeia_t atual, destino;
    personalizado_config_t pendente;
    uint32_t transicao;
    bool tem_pendente;
} personalizado_motor_t;

void personalizado_padrao(personalizado_parametros_t *p);
bool personalizado_validar(const personalizado_parametros_t *p);
bool personalizado_preparar(const personalizado_parametros_t *p, personalizado_config_t *c);
void personalizado_cadeia_iniciar(personalizado_cadeia_t *e, const personalizado_config_t *c);
int32_t personalizado_cadeia_processar(personalizado_cadeia_t *e, int32_t entrada,
                                      bool *saturou, bool *limitou);
void personalizado_motor_iniciar(personalizado_motor_t *e, const personalizado_config_t *c);
void personalizado_motor_configurar(personalizado_motor_t *e, const personalizado_config_t *c);
int32_t personalizado_motor_processar(personalizado_motor_t *e, int32_t entrada,
                                      bool *saturou, bool *limitou);
