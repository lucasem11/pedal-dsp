# ADC sem a compensação antiga — PEDAL_R9

Em 23/11/2026 foram retirados os dois capacitores cerâmicos do filtro LIN/RIN do PCM1808. Os eletrolíticos de acoplamento e alimentação ficaram no módulo. A resposta analógica após o retrabalho ainda depende de medição em bancada.

## O que mudou

R3–R8 corrigiam a atenuação analógica inferida de um polo de aproximadamente
203 Hz. A correção elevava os agudos, limitava a banda em 9 kHz e aplicava
ganho final 0,5. Depois do retrabalho, essa curva de correção deixa de ser
adequada: mantê-la reforçaria frequências altas sem a perda que ela compensava.

R9 usa `audio_input.c`: extrai PCM24 do slot I²S, aplica somente ganho fixo
0,5 (−6,02 dB) e recompõe o slot com padding zero. Arredonda simetricamente
os empates para longe de zero. Não há filtro, histórico, AGC ou boost.
`adc_compensation.c/.h` permanece como referência histórica e para testes
de regressão; está fora da lista de fontes do componente ESP32.

O motor de efeitos recebe essa entrada com ganho 0,5. Hard clips, curvas,
assimetria, EQs, filtros do Personalizado, gate, mistura e volumes conservam
os mesmos algoritmos e parâmetros. O corte continua referido a %FS PCM24
depois do ganho de entrada. Gráficos dos EQs continuam representando somente
os filtros próprios do Personalizado.

Wi-Fi, salvamento/recuperação dos ajustes, GPIOs, clocks e DMA mantidos.
Configurações salvas não são apagadas ou reescaladas. Elas podem produzir
outro equilíbrio de saturação/timbre devido à mudança física na entrada.

## Primeiro teste

1. Grave a R9 pelo procedimento normal. Esta versão corresponde ao módulo
   com os dois cerâmicos do antigo filtro LIN/RIN removidos.
2. Abra http://192.168.4.1 e **selecione Bypass → Aplicar**. O boot recupera
   o modo salvo, que pode ser um efeito.
3. Use senoide, por exemplo 400 mVpp na entrada da placa, abaixo do recorte
   do estágio analógico. Mantenha a amplitude real constante ao variar frequência.
4. Compare 100 Hz, 500 Hz, 1 kHz, 3 kHz e 6 kHz. Aguarde pelo menos 2–3 s
   após cada mudança para as janelas de diagnóstico se renovarem.
5. Anote pico RX, pico TX e Vpp em LOUT. RX deve deixar de apresentar a
   queda forte anterior se o retrabalho corrigiu o RC; em Bypass, TX deve
   ser aproximadamente metade de RX. Vpp em LOUT deve acompanhar frequência
   e amplitude do sinal, respeitando a relação de ganho dos conversores.

Esse teste não exige igualdade de Vpp entre entrada física e LOUT: o ganho
digital é 0,5 e há escalas/atenuações analógicas distintas. O importante
inicialmente é a constância com a frequência e ausência de recorte.
RX/TX/DMA devem permanecer próximos de 48.000 quadros/s e os erros sem crescer.
Depois compare guitarra e os efeitos, ajustando Drive/Volume se necessário.

A página mostra **Sem compensação / ganho fixo 50%**. Serial identifica R9 e
`EQ_ADC=OFF entrada=50%`. A API conserva `saturacoes_eq` em zero e acrescenta
`compensacao_adc_ativa:false` e `ganho_entrada_permil:500`.

## Verificação no computador

Testado o C real: 100.000 amostras aleatórias/extremos, padding, arredondamento,
saída sem cauda e Bypass exato após ganho 0,5. Em senoides de amplitude fixa,
resposta digital de 20 Hz–20 kHz com variação de 0,00000667 dB por quantização.
Esse resultado não caracteriza filtros/ruído analógicos nem comprova o retrabalho.

Regressões de efeitos, controles, concorrência, retenção simulada, curvas EQ e
página passaram. Comparação de fontes com o snapshot R8 confirmou algoritmos,
tabelas, armazenamento, scripts EQ/gestos e sdkconfig idênticos. A análise de
assimetria anterior continua válida para o motor em si; a amplitude que chega
a ele agora depende do módulo modificado e do ganho fixo.
