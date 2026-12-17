# Página e retenção — PEDAL_R8

R8 mantém os efeitos e seus parâmetros da R7. Acrescenta visualização dos
filtros e salvamento dos ajustes, sem mudar o som dos algoritmos.

## Ajustar, ouvir e guardar

1. Conecte ao Wi-Fi Pedal-DSP, senha pedaldsp, e abra http://192.168.4.1.
2. Selecione um modo e ajuste os controles. Os gráficos mostram a prévia.
3. Pressione **Aplicar** para ouvir. Isso não grava a memória permanente.
4. Para recuperar essa configuração ao ligar, pressione **Salvar para a próxima vez**
   e aguarde a confirmação. Há uma breve pausa no áudio durante a gravação.
5. Desligue e ligue para conferir. O modo salvo também é recuperado.

O salvamento inclui modo, corte/nível dos modelos antigos e os 15 ajustes do
Personalizado. O botão fica desabilitado com edições pendentes, durante uma
requisição, se já estiver tudo salvo ou se a memória estiver indisponível.
Restaurar os padrões altera o formulário; Aplicar torna esses padrões ativos
e Salvar passa a recuperá-los no próximo boot. Não existe salvamento automático.

Uma gravação com os mesmos valores é evitada. Se o registro não existir, for
incompatível ou falhar no CRC/validação, o boot usa Bypass e ajustes padrão.
O firmware não apaga automaticamente a partição NVS em caso de falha.
Uma atualização normal do programa preserva NVS; apagar a flash inteira
remove os ajustes salvos.

## Ler os gráficos

A página divide o Personalizado em três partes:

- **Antes da distorção:** corte de graves e EQ de entrada.
- **Distorção:** Drive, curva, estágios, assimetria e controle do gate.
- **Depois da distorção:** EQ de saída, brilho, mistura e Volume.

Essa organização é visual. O gate continua detectando o envelope na entrada
e atuando no final da cadeia, como na R7.

No gráfico de entrada, a curva colorida combina o passa-altas de aperto com
as bandas de 120 Hz, 800 Hz e 2,5 kHz. No de saída, combina brilho/passa-baixas
com 150 Hz, 900 Hz e 3 kHz. A curva cinza tracejada representa somente as três
bandas de EQ. Quando as curvas coincidem, a colorida pode cobrir a tracejada.

O eixo horizontal é logarítmico, de 20 Hz a 20 kHz; o vertical mostra ganho
em dB e ajusta sua faixa para caber a resposta. Zero dB significa ganho
unitário naquela frequência. A escala vertical pode diferir entre os gráficos.

São as respostas dos filtros lineares de cada seção na cadeia processada.
Não incluem Volume, mistura limpa, Drive, distorção, compensação do ADC,
oversampling, bloqueio DC ou o circuito físico. Portanto não representam
o ganho total entrada→saída nem preveem a amplitude de um harmônico criado
pela distorção. Mistura em 0% desvia os EQs, mas mantém os gráficos como
referência dos ajustes da cadeia processada.

O navegador reproduz as fórmulas RBJ de `dsp_filters.c`, com arredondamento
dos coeficientes para float32. Para cada filtro calcula a magnitude de
`H(z) = (b0+b1 z⁻¹+b2 z⁻²)/(1+a1 z⁻¹+a2 z⁻²)` em 48 kHz e soma os ganhos
em dB dos filtros em cascata. O desenho usa 181 pontos logarítmicos.
Não há transmissão de áudio nem requisições adicionais durante o arraste.

## Usar no celular

Arraste na horizontal para alterar um slider. Um movimento vertical sobre
ele rola a página e mantém o ajuste; tocar no trilho não salta o valor.
Há uma pequena distância inicial para distinguir os dois gestos. Mouse e
teclado usam o controle habitual. Validado em Chromium com toque emulado;
a experiência no celular físico ainda precisa ser conferida.

## Implementação e verificação

`settings_codec` define um registro little-endian de 84 bytes, com assinatura,
versão, parâmetros e CRC32; só aceita faixas válidas. `settings_store` usa
namespace NVS `pedal`, chave `config`, e só publica o novo estado salvo após
`nvs_commit` bem-sucedido. Recupera antes de iniciar áudio/rede.

Ao salvar, o servidor CPU0 pede pausa; o áudio CPU1 silencia XSMT, para os
dois canais I²S e confirma a pausa antes de acessar flash. Após a tentativa
de gravação, retoma com buffers zerados, filtros reinicializados e oito
blocos estáveis antes de liberar XSMT. Essa pausa é intencional, porque a
gravação de flash pode suspender execução. Aplicar mantém as transições de
áudio anteriores, sem gravação. GPIOs, clocks, DMA e algoritmos DSP preservados.

Passaram build ESP-IDF 6.0.2/ESP32, regressões C/JS, memória simulada com
falhas/corrupção, 102 filtros × 300 frequências JS contra C e testes reais
de navegador desktop/toque emulado. As fontes de DSP/tabelas/sdkconfig foram
comparadas com a R7. Os ensaios dessa revisão foram feitos no computador.

Na bancada, conferir Salvar→desligar→ligar, retomada do áudio após Salvar,
gestos no celular e contadores RX/TX/DMA em funcionamento normal. O defeito
anterior de dois estágios continua sem validação física de correção.

Referências: [NVS do ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.0.2/esp32/api-reference/storage/nvs_flash.html),
[gestos touch-action](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Properties/touch-action)
e [RBJ Audio EQ Cookbook](https://webaudio.github.io/Audio-EQ-Cookbook/audio-eq-cookbook.html).
