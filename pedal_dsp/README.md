# Firmware R11

ESP32 com áudio mono PCM24 a 48 kHz e interface web local.

## Compilar, gravar e testar

Na pasta `pedal_dsp`, com ESP-IDF 6.0.2 e alvo `esp32`:

~~~powershell
idf.py build
idf.py -p COM6 flash monitor
~~~

Substitua `COM6` pela porta do ESP32. O monitor serial usa 115200 baud.

Para rodar os testes no Windows, use GCC de 64 bits, Python com NumPy e Node.js.

~~~powershell
.\tests\run_host_tests.ps1
~~~

O teste rápido da interface é `node tests/test_web_ui.cjs`. Os testes com Chromium usam Playwright. As fontes de comparação com as versões R5 e R6 ficam em [tests/referencias](tests/referencias/).

## Usar o pedal

Conecte-se à rede **Pedal-DSP**, senha **pedaldsp**, e abra **http://192.168.4.1**. **Aplicar** envia os ajustes ao pedal. **Salvar para a próxima vez** grava os ajustes aplicados na NVS e pode causar uma breve pausa no áudio.

O medidor mostra o pico do ADC antes do ganho digital. Os avisos entram em 90% e 98% do fundo de escala (FS). Os gráficos mostram a resposta dos filtros lineares do Personalizado. No celular, arraste os controles na horizontal para ajustar e na vertical para rolar.

[Manual](docs/guia_uso/Manual_Pedal_DSP.pdf) · [Prévia da interface](previews/LEIA-ME.md)

## Modos

| Modo | Processamento |
| --- | --- |
| Bypass | Ganho digital fixo de 0,5 na entrada |
| Hard clipping original | Recorte entre −T e +T |
| Hard clipping com ganho | Recorte em ±T, seguido de ganho S/T e limite em ±S |
| Personalizado | Equalização antes e depois de um ou dois estágios de saturação |

Nos modos de hard clipping, T varia de 0,1% a 100% FS, com padrão de 10%. No modo com ganho, S varia de 0% a 80% FS, com padrão de 80%.

### Personalizado

| Controle | Faixa | Padrão |
| --- | --- | --- |
| Drive | 0 a 80 dB | 30 dB |
| Curva | Suave ou dura | Suave |
| Estágios | 1 ou 2 | 1 |
| Assimetria | 0% a 100% | 0% |
| Aperto | 20 a 500 Hz | 80 Hz |
| EQ de entrada e de saída | −12 a +12 dB por banda | 0 dB |
| Brilho | 1.500 a 9.000 Hz | 6.000 Hz |
| Gate | Desligado ou −89 a −20 dBFS | Desligado |
| Mistura | 0% a 100% | 100% |
| Volume | −40 a 0 dB | −12 dB |

O EQ de entrada age em 120 Hz, 800 Hz e 2,5 kHz. O de saída age em 150 Hz, 900 Hz e 3 kHz. O EQ de entrada muda quanto cada faixa excita a saturação. O de saída altera o equilíbrio do sinal já distorcido.

A cadeia passa por Aperto, EQ de entrada, saturação, bloqueio DC, EQ de saída, Brilho, mistura, gate e volume. A saturação usa FIRs de 49 coeficientes para trabalhar a 192 kHz internamente e voltar a 48 kHz. A curva suave usa uma tabela de tangente hiperbólica. Com dois estágios, o Drive em dB é dividido entre eles e há filtragem intermediária. O limite final é ±80% FS.

## Arquivos e hardware

- [Áudio I²S e DMA](main/audio_engine.c)
- [Motor de efeitos](main/effect_engine.c), [modo Personalizado](main/custom_effect.c) e [filtros](main/dsp_filters.c)
- [Servidor web](main/web_interface.c) e [interface](main/web/)
- [PCB V3](../hardware/eletronica/) e [estudos de bancada](docs/)

| Sinal | GPIO |
| --- | ---: |
| MCLK | 0 |
| BCK | 27 |
| LRCK | 26 |
| PCM1808 DOUT | 34 |
| PCM5102A DIN | 25 |
| PCM5102A XSMT | 33 |

I²S Philips, amostras de 24 bits em slots de 32 bits e DMA com seis descritores de 48 quadros. O áudio roda no CPU1. Wi-Fi, controles e diagnóstico ficam no CPU0.

## API

| Rota | Função |
| --- | --- |
| `GET /api/status` | Controles, medidor e diagnóstico |
| `POST /api/config` | Modo e parâmetros dos hard clippings |
| `POST /api/personalizado` | Parâmetros do Personalizado |
| `POST /api/salvar` | Grava os ajustes aplicados |
| `POST /api/entrada/zerar` | Zera o aviso e o pico de entrada retido |

O firmware valida os modos legados em [control_protocol.c](main/control_protocol.c) e o Personalizado em [custom_control.c](main/custom_control.c). As faixas do Personalizado ficam em [custom_effect.h](main/custom_effect.h).

## Notas de bancada

A entrada da R11 usa ganho fixo de 0,5. A compensação antiga do ADC fica nas referências de teste. [Mudança na R9](docs/GUIA_ADC_SEM_COMPENSACAO_R9.md)

A revisão com dois estágios ainda precisa de reteste em placa após as otimizações. [Diagnóstico](docs/DIAGNOSTICO_GLITCHES_R6_2026-11-16.md)
