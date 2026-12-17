#include "custom_control.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static personalizado_publicado_t publicado;
static uint32_t ocupado, versao_publicada;

static bool tentar_travar(void)
{
    uint32_t esperado = 0;
    return __atomic_compare_exchange_n(&ocupado, &esperado, 1U, false,
                                       __ATOMIC_ACQUIRE, __ATOMIC_RELAXED);
}
static void destravar(void) { __atomic_store_n(&ocupado, 0U, __ATOMIC_RELEASE); }

void personalizado_controle_inicializar(void)
{
    personalizado_parametros_t p;
    personalizado_padrao(&p);
    (void)personalizado_controle_atualizar(&p);
}

bool personalizado_controle_atualizar(const personalizado_parametros_t *p)
{
    personalizado_config_t config;
    if (!personalizado_preparar(p, &config)) return false;
    /* Coeficientes ja calculados: secao curta, sem matematica/transcendentes. */
    while (!tentar_travar()) {}
    publicado.config = config;
    if (++publicado.versao == 0) publicado.versao = 1;
    __atomic_store_n(&versao_publicada, publicado.versao, __ATOMIC_RELEASE);
    destravar();
    return true;
}

bool personalizado_controle_tentar_obter(uint32_t versao, personalizado_publicado_t *p)
{
    if (__atomic_load_n(&versao_publicada, __ATOMIC_ACQUIRE) == versao ||
        !tentar_travar()) return false;
    *p = publicado;
    destravar();
    return true;
}

void personalizado_controle_obter(personalizado_parametros_t *p)
{
    while (!tentar_travar()) {}
    *p = publicado.config.p;
    destravar();
}

bool personalizado_decodificar(const char *corpo, size_t tamanho, personalizado_parametros_t *p)
{
    if (!corpo || !p || tamanho == 0 || tamanho >= 512 || memchr(corpo, 0, tamanho)) return false;
    personalizado_parametros_t candidato;
    personalizado_padrao(&candidato);
    uint32_t campos = 0;
    size_t inicio = 0;
    while (inicio < tamanho) {
        size_t igual = inicio;
        while (igual < tamanho && corpo[igual] != '=' && corpo[igual] != '&') ++igual;
        if (igual == tamanho || corpo[igual] != '=') return false;
        size_t campo;
        for (campo=0; campo<personalizado_num_campos; ++campo) {
            const char *nome = personalizado_campos[campo].nome;
            if (strlen(nome) == igual-inicio && memcmp(corpo+inicio, nome, igual-inicio) == 0) break;
        }
        if (campo == personalizado_num_campos || (campos & (1U << campo))) return false;
        size_t fim = igual+1;
        bool negativo = false;
        if (fim < tamanho && corpo[fim] == '-') { negativo = true; ++fim; }
        if (fim == tamanho || corpo[fim] == '&') return false;
        uint32_t valor = 0;
        while (fim < tamanho && corpo[fim] != '&') {
            const unsigned char c = (unsigned char)corpo[fim++];
            if (c < '0' || c > '9') return false;
            if (valor > ((uint32_t)INT32_MAX-(uint32_t)(c-'0'))/10U) return false;
            valor = valor*10U+(uint32_t)(c-'0');
        }
        *(int32_t *)((char *)&candidato+personalizado_campos[campo].offset) =
            negativo ? -(int32_t)valor : (int32_t)valor;
        campos |= 1U << campo;
        if (fim == tamanho) break;
        inicio = fim+1;
        if (inicio == tamanho) return false;
    }
    const uint32_t todos = (1U << personalizado_num_campos)-1U;
    /* Clientes R6 podem enviar os 12 campos originais: EQ de entrada neutro.
       Um cliente novo deve enviar o trio completo, sem aceitar grupos parciais. */
    const uint32_t campos_r6 = (1U << 12)-1U;
    if ((campos != todos && campos != campos_r6) || !personalizado_validar(&candidato)) return false;
    *p = candidato;
    return true;
}

int personalizado_formatar_json(char *destino, size_t tamanho, const personalizado_parametros_t *p)
{
    if (!destino || tamanho < 3) return -1;
    size_t usados = 0;
    destino[usados++] = '{';
    for (size_t i=0; i<personalizado_num_campos; ++i) {
        const personalizado_campo_t *f = &personalizado_campos[i];
        const int v = *(const int32_t *)((const char *)p+f->offset);
        const int n = snprintf(destino+usados, tamanho-usados, "%s\"%s\":%d", i ? "," : "", f->nome, v);
        if (n < 0 || (size_t)n >= tamanho-usados) return -1;
        usados += (size_t)n;
    }
    if (usados+2 > tamanho) return -1;
    destino[usados++] = '}'; destino[usados] = 0;
    return (int)usados;
}
