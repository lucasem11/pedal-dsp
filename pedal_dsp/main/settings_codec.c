#include "settings_codec.h"
#include "custom_control.h"
#include <string.h>
#define AJUSTES_MAGIC 0x50445338U
#define AJUSTES_VERSAO 1U
_Static_assert(sizeof(personalizado_parametros_t) == 15U*4U, "atualizar formato ao alterar parametros");
static void escrever_u32(uint8_t *p, uint32_t v)
{
    for (unsigned i=0; i<4; ++i) p[i] = (uint8_t)(v >> (8U*i));
}
static uint32_t ler_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static uint32_t crc32(const uint8_t *p, size_t n)
{
    uint32_t crc = UINT32_MAX;
    for (size_t i=0; i<n; ++i) {
        crc ^= p[i];
        for (unsigned j=0; j<8; ++j) crc = (crc>>1) ^ (0xedb88320U & (0U-(crc&1U)));
    }
    return ~crc;
}
static bool validar(const ajustes_t *p)
{
    return p && p->audio.modo >= DISTORCAO_BYPASS && p->audio.modo <= DISTORCAO_PERSONALIZADO &&
        p->audio.limiar_permil >= AUDIO_LIMIAR_MIN_PERMIL &&
        p->audio.limiar_permil <= AUDIO_LIMIAR_MAX_PERMIL &&
        p->audio.nivel_saida_permil <= AUDIO_NIVEL_SAIDA_MAX_PERMIL && personalizado_validar(&p->custom);
}
bool ajustes_codificar(const ajustes_t *p, uint8_t *d, size_t n)
{
    if (!d || n != AJUSTES_BLOB_BYTES || !validar(p)) return false;
    escrever_u32(d, AJUSTES_MAGIC); escrever_u32(d+4, AJUSTES_VERSAO);
    escrever_u32(d+8, (uint32_t)p->audio.modo);
    escrever_u32(d+12, p->audio.limiar_permil);
    escrever_u32(d+16, p->audio.nivel_saida_permil);
    for (size_t i=0; i<personalizado_num_campos; ++i) {
        int32_t v;
        memcpy(&v, (const char *)&p->custom+personalizado_campos[i].offset, sizeof(v));
        escrever_u32(d+20+4*i, (uint32_t)v);
    }
    escrever_u32(d+80, crc32(d,80));
    return true;
}
bool ajustes_decodificar(const uint8_t *s, size_t n, ajustes_t *p)
{
    if (!s || !p || n != AJUSTES_BLOB_BYTES || ler_u32(s) != AJUSTES_MAGIC ||
        ler_u32(s+4) != AJUSTES_VERSAO || ler_u32(s+80) != crc32(s,80)) return false;
    const uint32_t modo = ler_u32(s+8);
    if (modo > DISTORCAO_PERSONALIZADO) return false;
    ajustes_t candidato = {.audio = {(modo_distorcao_t)modo, ler_u32(s+12), ler_u32(s+16)}};
    for (size_t i=0; i<personalizado_num_campos; ++i) {
        uint32_t bits = ler_u32(s+20+4*i);
        memcpy((char *)&candidato.custom+personalizado_campos[i].offset, &bits, sizeof(bits));
    }
    if (!validar(&candidato)) return false;
    *p = candidato;
    return true;
}
bool ajustes_iguais(const ajustes_t *a, const ajustes_t *b)
{
    uint8_t x[AJUSTES_BLOB_BYTES], y[AJUSTES_BLOB_BYTES];
    return ajustes_codificar(a,x,sizeof(x)) && ajustes_codificar(b,y,sizeof(y)) && memcmp(x,y,sizeof(x)) == 0;
}
void ajustes_obter_atuais(ajustes_t *p)
{
    audio_controle_obter(&p->audio);
    personalizado_controle_obter(&p->custom);
}
