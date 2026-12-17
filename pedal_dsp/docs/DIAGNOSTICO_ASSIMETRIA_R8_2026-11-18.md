# Verificação da assimetria — 18/11/2026

A assimetria foi pouco visível no osciloscópio. Os testes do código da R8 confirmaram a atuação do controle, com efeito menor quando os dois semiciclos passam quase todo o tempo saturados.

## Implementação existente

O campo `assimetria` participa do formulário, validação, publicação e preparo
dos coeficientes. Converte 0–100 em bias 0–0,6. Cada estágio usa
`curva(ganho * entrada + bias) - curva(bias)`. A cadeia remove a componente
contínua com o bloqueio DC de 20 Hz antes do EQ de saída. Portanto o resultado
estável pode ficar centrado próximo de zero mesmo com assimetria ativa.

Na curva dura, os limiares antes da curva deslocada são `1-bias` e `-1-bias`.
Em 100%, tornam-se +0,4 e −1,6. Para entrada pequena que não alcança nenhum
limiar, `clamp(u+bias)-bias` continua igual a `u`: não há assimetria observável.
Perto do começo da saturação, uma metade recorta antes da outra e a mudança
é marcante. Se o sinal amplificado excede muito os dois limiares, ambas as
metades passam quase todo o tempo nos patamares de saturação. O efeito relativo
do deslocamento diminui, e o bloqueio DC remove a diferença de média.

Isso não é falha de transmissão do slider, mas limita a utilidade do controle
com Drive muito alto. Aumentar sua ação nesse regime exigiria outra estratégia
de assimetria e uma alteração de firmware. Não foi realizada nesta verificação.

## Teste do C real no computador

`tests/analyze_asymmetry.py` usa a biblioteca de host da R8. Entrada sintética
de 500 Hz, pico 20% FS já após a compensação ADC; corte de graves 20 Hz, EQs
neutros, brilho 9 kHz, gate desligado, mistura 100%, Volume −12 dB. Compara
assimetria 0 e 100 nas duas curvas, 1/2 estágios e Drive 0/6/12/18/24/30/45/60/80.
Descarta o primeiro segundo e analisa o segundo. Sem atuação do limitador final.

Na curva dura de um estágio:

| Drive | Diferença RMS entre saídas, relativa à saída em 0% | H2/H1 em 100% |
|---|---:|---:|
| 0 dB | abaixo de 0,001% | −136,38 dB |
| 12 dB | 24,90% | −15,38 dB |
| 18 dB | 30,49% | −10,69 dB |
| 30 dB | 17,13% | −20,55 dB |
| 45 dB | 4,40% | −35,52 dB |
| 60 dB | 0,102% | −71,40 dB |
| 80 dB | abaixo de 0,001% | −152,31 dB |

A curva suave também respondeu, com diferença RMS de 23,42% em 18 dB e
0,436% em 60 dB no mesmo ensaio de um estágio. A média de saída permaneceu
abaixo de 0,0001 FS nos casos testados, como esperado do bloqueio DC.
Números são específicos da amplitude/frequência/amostragem do ensaio;
não definem um Drive universal para funcionamento na placa.

Resultados completos: `build/asymmetry_r8.csv`; gráfico comparativo:
`build/asymmetry_r8.png`. Gráfico mostra o C, sem modelar conversores ou PCB.

## Comparação sugerida na bancada

No Personalizado, selecionar curva dura, um estágio, EQs neutros, gate
desligado e mistura 100%. Volume −18 dB ajuda a evitar o limitador final.
Aplicar senoide de 500 Hz. Com assimetria em 0%, ajustar Drive apenas até os
picos começarem a recortar. Manter entrada/Drive e comparar 0% com 100%,
pressionando Aplicar após cada mudança. A posição necessária de Drive depende
do nível real de entrada. Usar LOUT, trigger de borda em torno de 0 V e
250–500 µs/div; ajustar a escala vertical ao sinal.

Para repetir a comparação em bancada, registre Drive, nível de entrada e curva. Esses valores ficaram sem registro na primeira observação.
