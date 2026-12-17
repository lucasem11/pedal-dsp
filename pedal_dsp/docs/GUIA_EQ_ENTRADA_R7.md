# EQ antes e depois da distorção — R7

A R7 introduziu o EQ de entrada no modo Personalizado e passou a usar um estágio como padrão. A curva dura e a escala do Drive foram mantidas.

## Caminho e controles

Entrada compensada → corte de graves → **EQ de entrada** → Drive/saturação
→ **EQ de saída** → Brilho → mistura → Gate → Volume → proteção.

| Banda | EQ de entrada, novo | EQ de saída, preservado |
|---|---|---|
| Graves | Shelf em 120 Hz | Shelf em 150 Hz |
| Médios | Pico em 800 Hz, Q=0,8 | Pico em 900 Hz, Q=0,8 |
| Agudos | Shelf em 2,5 kHz | Shelf em 3 kHz |

Todos os ganhos vão de **−12 a +12 dB**, começando em zero. Zero é neutro;
as bandas neutras são puladas no processamento. As frequências são fixas.
Shelves atuam em regiões amplas: 120 Hz é a região de transição dos graves,
não um corte abrupto que afeta apenas uma frequência. O pico de médios é
também relativamente largo, não um seletor de nota.

O EQ de entrada escolhe o equilíbrio que chega à saturação. Reduzir graves
antes do recorte pode impedir que eles dominem a distorção das outras
componentes. Reforçar médios pode fazer essa região saturar com mais facilidade;
atenuar agudos pode reduzir quanto ataque/ruído agudo excita o recorte.
O resultado depende do instrumento e do Drive, principalmente ao tocar acordes.
É um ajuste digital depois da captura: não muda a tensão física no ADC.

O EQ de saída ajusta o som já distorcido, incluindo harmônicos criados pelo
processamento. Reforçar agudos nesse ponto não refaz a saturação anterior:
torna mais presentes os componentes que já saíram dela.

Os dois EQs atuam por faixa de frequência. O de entrada também atua nos harmônicos do instrumento, e o de saída atua nas fundamentais e nos harmônicos presentes após a saturação.

Com pouco recorte, os resultados antes/depois podem parecer semelhantes.
Com saturação forte, a ordem faz mais diferença porque o recorte não é uma
operação linear. Um corte de médios antes pode evitar a criação de certos
harmônicos; o mesmo corte depois não desfaz essa criação.

## Por que manter o corte de graves

Ele é um **passa-altas de 12 dB por oitava**, regulável de 20 a 500 Hz,
antes da saturação. A atenuação continua aumentando abaixo da frequência
de corte. O controle Graves do EQ é um shelf: chega a um ganho finito de,
por exemplo, −6 dB, e não continua eliminando o extremo grave.

Use o filtro para retirar subgraves ou apertar o som; use o EQ para ajustar
o corpo da região grave. Para comparar com a R6, mantenha o filtro na mesma posição e deixe o EQ de entrada em **0 dB**.

## Drive ampliado e curvas

A faixa passou de **0–60 para 0–80 dB**, sem reescalar os valores antigos.
60 dB continuam equivalendo a 1.000× de ganho nominal; 80 dB equivalem a
10.000× antes das curvas. Dois estágios dividem esse ganho: 80 dB totais
significam 40 dB/100× em cada um, intercalados pelas curvas e pelo filtro.
Isso não significa que a saída final cresça 10.000×: a saturação limita o
sinal e o Volume continua controlando a saída.

Os 20 dB adicionais são viáveis numericamente sem aumentar o número de
operações por amostra. Também podem tornar mais presente o ruído capturado.
O teto final de 80% FS continua existindo.

**Suave e dura foram conservadas.** A curva suave usa tanh; com ganho muito
alto, quase toda a onda chega aos patamares, e ela também se aproxima de uma
onda quadrada. Por isso a diferença pode ficar pequena no osciloscópio.
Para comparar, use um estágio, assimetria zero e reduza Drive até a onda
começar a deformar. Observe o arredondamento perto dos picos e ajuste Volume
para uma comparação sonora sem grande diferença de nível. Não é preciso
alterar o modo duro para tornar a curva suave mais visível.

## Sequência de teste

1. Selecione curva dura, um estágio e os três ganhos do EQ de entrada em zero.
2. Mantenha Drive, EQ de saída e Volume; altere uma banda de entrada por vez,
   começando com pequenos cortes/reforços de 3–6 dB.
3. Volte a banda de entrada a zero e compare com um ajuste na região
   correspondente do EQ de saída. As frequências de entrada/saída são próximas,
   mas não idênticas; escute tanto o timbre quanto a intensidade da distorção.
4. Depois experimente o Drive adicional. Gate desligado facilita avaliar
   sustentação e investigar qualquer engasgo.

Mistura 0% usa o ramo limpo alinhado e não recebe os EQs do ramo distorcido;
ainda passa por Gate, Volume e proteção. Não substitui o Bypass aprovado.
Os parâmetros ficam em RAM e retornam aos padrões ao reiniciar.

## Dois estágios e diagnóstico

R7 reduz o custo do caminho por amostra com otimização de compilação,
código/tabelas em memória interna, bandas neutras puladas e uma simplificação
da mistura já estabilizada. As curvas e FIRs antigos foram mantidos.
O tamanho dos buffers DMA ficou igual ao da R6.

Essas mudanças precisam ser testadas fisicamente: **não há confirmação de
que os engasgos de dois estágios acabaram**. A página agora mostra também
tempo médio por bloco e o total de blocos acima do tempo disponível,
além do máximo e das falhas anteriores. O tempo nominal é 1.000 µs por
bloco de 48 quadros. Interrupções também entram na medida; esses números
ajudam o diagnóstico, mas não medem diretamente cada lacuna do DAC.
Compare também com os controles parados: ao aplicar um ajuste, o motor
cruza temporariamente duas cadeias por aproximadamente 10 ms, aumentando
o trabalho durante essa transição.

Referências de implementação: [RBJ Audio EQ Cookbook](https://webaudio.github.io/Audio-EQ-Cookbook/audio-eq-cookbook.html)
e [JUCE, waveshaping e ganho antes da saturação](https://juce.com/tutorials/tutorial_dsp_convolution/).
