#pragma once
#include "audio_control.h"
#include "custom_effect.h"
typedef struct { audio_parametros_t audio; personalizado_parametros_t custom; } ajustes_t;
/* Little-endian: magic, versao, 18 inteiros, CRC32. */
#define AJUSTES_BLOB_BYTES 84U
bool ajustes_codificar(const ajustes_t *p, uint8_t *destino, size_t tamanho);
bool ajustes_decodificar(const uint8_t *origem, size_t tamanho, ajustes_t *p);
bool ajustes_iguais(const ajustes_t *a, const ajustes_t *b);
void ajustes_obter_atuais(ajustes_t *p);
