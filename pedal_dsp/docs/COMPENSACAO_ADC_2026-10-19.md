# Ensaio TESTE_ADC_EQ_R3 — compensacao do modulo PCM1808

> Documento histórico da R3. Desde 04/11/2026 o código ativo é PEDAL_R4,
> com Wi-Fi e hard clipping: veja o README atual. As flags de ensaio e as
> instruções de retorno R2 abaixo pertencem ao snapshot em
> `../../historico/firmware_R3_validado_2026-10-19.zip`.

O firmware inicia em `TESTE_ADC_EQ_R3`, com `EQ=ON`. Recebe LIN do PCM1808,
compensa a queda de amplitude observada na entrada analogica do modulo e
envia o mesmo resultado aos canais L/R do PCM5102A. Wi-Fi, pagina web e
efeitos continuam fora do ensaio. Fs=48 kHz e todos os GPIOs permanecem
conforme a PCB.

Build ESP32/ESP-IDF 6.0.2 concluido: `build/hello_world.bin`, 853.632 bytes,
SHA256 `4892F75C5161659FD3AD6599E0B3C7D500D0C2EC38025C41C59AE06B899AA1A7`.
Em 19/10/2026, o usuario testou esta revisao na PCB e informou que funcionou
muito bem, declarando o ensaio validado. O caminho ADC -> ESP32 -> DAC com
compensacao esta aprovado funcionalmente. Nao foram enviadas novas medidas
numericas; a variacao de 0,490 dB abaixo continua sendo previsao do teste de host.

## Calibracao e limites

As medidas do usuario, com gerador nominalmente em 400 mVpp e ganho analogico
constante, ajustam um passa-baixas de primeira ordem de aproximadamente
203 Hz. A perda foi observada entre LIN do conector e VINL/pino 13 do ADC.
O filtro corrige essa resposta aproximadamente; ele nao recupera o SNR
perdido na conversao e deve ser desativado/recalibrado se o modulo for reparado.

O processamento em `main/adc_compensation.c` usa:

1. Inversa FIR de um polo: `a = exp(-2*pi*203/48000)`,
   `u[n] = x[n] + a/(1-a) * (x[n]-x[n-1])`, coeficiente em Q24.
2. Passa-baixas Butterworth de segunda ordem em 9 kHz, com pre-warp,
   coeficientes Q28 e acumulador de 64 bits.
3. Ganho final 0,5 (-6,02 dB), preservando folga para o primeiro teste.
4. Saturacao explicita em PCM24 antes de realinhar os dados em 32 bits.

A resposta em frequencia da cascata tem ganho maximo de aproximadamente
15,086x em 8,1 kHz e tende a zero em Nyquist. Nao ha ganho automaticamente
variavel nem compressor que possa esconder a variacao de amplitude do teste.
Os estados internos tem faixa maior que PCM24; o recorte ocorre somente na
saida. Cada amostra recortada incrementa `clip_TX`.

Para reproduzir os coeficientes do passa-baixas:
`w=2*pi*9000/48000`, `alpha=sin(w)/sqrt(2)`, `a0=1+alpha`;
`b0=b2=(1-cos(w))/(2*a0)`, `b1=(1-cos(w))/a0`,
`f1=2*cos(w)/a0`, `f2=-(1-alpha)/a0`.
Multiplicar cada valor por `2^28` e arredondar. Para a inversa FIR,
arredondar `(a/(1-a))*2^24`.

Referencias de projeto: [transformacao bilinear](https://docs.scipy.org/doc/scipy/reference/generated/scipy.signal.bilinear.html),
[Butterworth](https://docs.scipy.org/doc/scipy/reference/generated/scipy.signal.butter.html),
[PCM1808/TI](https://www.ti.com/lit/ds/symlink/pcm1808.pdf).

## Resultado previsto a partir das medidas

O teste executa o **codigo C real** em uma biblioteca de host, aplica senoides
com os picos RX medidos e mede a fundamental da saida por DFT. O resultado
abaixo e numerico, ainda nao uma medicao da PCB com R3.

| Frequencia | Pico RX medido | Amplitude TX prevista (PCM24) |
|---:|---:|---:|
| 50 Hz | 2.571.238 | 1.324.040 |
| 100 Hz | 2.449.746 | 1.365.417 |
| 200 Hz | 1.914.059 | 1.343.442 |
| 300 Hz | 1.492.067 | 1.331.117 |
| 400 Hz | 1.202.286 | 1.328.176 |
| 500 Hz | 1.006.368 | 1.337.379 |
| 1 kHz | 534.147 | 1.341.447 |
| 2 kHz | 275.257 | 1.358.002 |
| 3 kHz | 186.866 | 1.369.699 |
| 4 kHz | 141.409 | 1.361.613 |
| 5 kHz | 114.503 | 1.342.257 |
| 6 kHz | 96.244 | 1.294.546 |

Variacao entre extremos: aproximadamente 0,490 dB (5,8% de amplitude).
Nenhuma senoide de calibracao saturou. Ensaios adicionais verificam DC,
resposta impulsiva, assentamento, Nyquist, sobrecarga positiva/negativa e
100 mil amostras aleatorias de escala completa.

O silencio anterior com AFG1022 em DC 0 V e `Output ON` deu pico RX medio
de 7.414 (0,088% FS). O ruido **apos** a equalizacao precisa ser medido na
PCB: pico de uma janela nao informa seu espectro nem permite prever SNR.

## Como testar na PCB

1. Grave o projeto recompilado. No serial deve aparecer `TESTE_ADC_EQ_R3`
   e `EQ=ON`. A gravacao nao e executada pelo teste de host.
2. Use senoide de 400 mVpp, offset 0 V, mesmo ganho analogico da calibracao.
   Mude entre 100 Hz, 500 Hz, 1 kHz, 2 kHz e 6 kHz, esperando 2–3 s em cada.
3. Observe LOUT diretamente no modulo. A amplitude fundamental deve ficar
   aproximadamente constante, da ordem de 1 Vpp com a calibracao atual.
   A previsao absoluta depende do ganho analogico e do modulo DAC.
4. `pico_RX_1s` continua caindo com a frequencia porque mede **antes** da
   compensacao. `pico_TX_1s` deve ficar perto de 1,3–1,4 milhao com senoide
   limpa; ruido e interferencia podem aumentar esse maximo de janela.
5. `clip_TX=+0` significa nenhum recorte na ultima janela. Caso o contador
   cresca continuamente, diminua a amplitude do gerador ou o ganho analogico.
   RX/TX/DMA devem continuar proximos de 48.000/s, sem falhas crescentes.
6. Para medir silencio, repita DC 0 V com `Output ON`. Registre ambos os
   picos RX/TX e a forma de onda/RMS em LOUT. `Output OFF` produziu um
   residual muito maior e nao e a referencia usada para esta calibracao.

Para retornar ao loopback cru R2, defina `COMPENSACAO_ADC_ATIVA=0` no inicio
de `main/audio_engine.c` e recompile. Os modos de DAC isolado e de efeitos
normais continuam disponiveis pelas flags existentes; a compensacao desta
revisao e aplicada somente ao ensaio de loopback.

## Reexecutar a verificacao no computador

Com um GCC de host e Python com numpy:

```text
gcc -std=c11 -O2 -Wall -Wextra -Werror -ftrapv -shared -static-libgcc -Wl,--export-all-symbols main/adc_compensation.c -o build/adc_compensation_host.dll
python tests/test_adc_compensation.py build/adc_compensation_host.dll
```

A biblioteca de host e artefato de teste; o ESP32 usa o mesmo arquivo C
compilado pelo ESP-IDF. Os coeficientes sao fixos: alterar as constantes de
frequencia requer recalcular os valores e repetir esta verificacao.
