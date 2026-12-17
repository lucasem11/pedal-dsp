# Como usar os controles do Personalizado — R6

> Registro da R6. Na R7 há EQ de entrada, Drive até 80 dB e padrão de um
> estágio. Veja [o guia R7](GUIA_EQ_ENTRADA_R7.md) para as diferenças atuais.

Este guia descreve o modo Personalizado implementado na R6. Os outros três
modos mantêm seus próprios ajustes e comportamento aprovados.

Caminho simplificado:
**entrada compensada → corte de graves → Drive/saturação → EQ → Brilho →
mistura limpa/processada → Gate → Volume → proteção de saída.**

Curva, Estágios e Assimetria atuam no bloco de saturação.
O Gate mede o nível da entrada compensada e aplica seu ganho depois da mistura.
A saturação trabalha internamente a 4×; os conversores continuam em 48 kHz.

## 1. Drive — 0 a 60 dB; padrão 30 dB

**Serve para:** determinar com que intensidade o sinal entra na saturação.

**Como é feito:** multiplica as amostras por um ganho calculado a partir de
`10^(Drive/20)`. Em dois estágios, esse ganho total é distribuído entre ambos.
Não aumenta a tensão física que chega ao ADC.

| Drive | Ganho total antes das curvas |
|---:|---:|
| 0 dB | 1× |
| 6 dB | aproximadamente 2× |
| 20 dB | 10× |
| 40 dB | 100× |
| 60 dB | 1.000× |

**O que ouvir:** baixo Drive tende a conservar mais a execução; aumentando,
mais da onda entra na região de saturação, com mais deformação e compressão.
Também pode evidenciar ruído. A intensidade depende do nível da guitarra.

No caso simples de um estágio duro, simétrico, Drive de 40 dB faz o limite
unitário ser alcançado com aproximadamente 1% FS na entrada desse estágio.
Isso ajuda a relacionar Drive ao corte dos modelos anteriores; filtros,
assimetria e curvas suaves impedem uma conversão universal entre os controles.

## 2. Curva de saturação — suave ou dura; padrão suave

**Serve para:** escolher a forma matemática da deformação.

**Como é feito:** a suave aproxima `tanh(x)` por uma tabela interpolada,
arredondando progressivamente a onda. A dura preserva a parte entre os limites
e recorta os valores que os ultrapassam. Com assimetria, a posição da curva
também é deslocada internamente.

**O que ouvir:** com sinal suficiente para saturar, a suave tende a uma
transição mais arredondada; a dura a um recorte mais incisivo. Suave não
significa necessariamente pouca distorção: Drive alto também a satura bastante.
Em sinal pequeno, a dura pode ainda estar totalmente linear enquanto a suave
já produz uma pequena curvatura. Não são controles de tempo de resposta.

## 3. Estágios — um ou dois; padrão dois

**Serve para:** escolher quantas etapas de ganho/saturação ficam em sequência.

**Como é feito:** com dois estágios, o ganho total de Drive é dividido entre
eles e há um filtro de agudos intermediário, perto de 12 kHz. Por exemplo,
30 dB totais viram aproximadamente 15 dB em cada etapa.

**O que ouvir:** a segunda etapa trabalha sobre o sinal e os harmônicos
produzidos pela primeira, alterando textura e compressão. Pode soar mais
encorpado ou saturado, dependendo do ajuste. Não significa dobrar o Drive;
a distribuição do processamento é que muda.

## 4. Assimetria — 0 a 100%; padrão 0%

**Serve para:** fazer as duas metades da onda receberem tratamentos diferentes.

**Como é feito:** desloca matematicamente a curva de saturação, subtrai sua
resposta ao zero e depois remove a componente contínua por um filtro.
É um bias digital: não modifica polarização ou alimentação da placa.

**O que ouvir:** pode acrescentar harmônicos pares e mudar bastante a textura,
inclusive o volume percebido. Em 0% a curva é simétrica. Em valores maiores,
uma metade chega à saturação antes da outra. 100% não significa "100% mais
distorção" nem é uma medida da quantidade de harmônicos.

## 5. Corte de graves antes da distorção — 20 a 500 Hz; padrão 80 Hz

**Serve para:** controlar quanto conteúdo grave entra na saturação.

**Como é feito:** um filtro passa-altas de segunda ordem atenua progressivamente
o que está abaixo da frequência escolhida. Não corta tudo de uma vez.

**O que ouvir:** perto de 20 Hz preserva mais peso. Subindo para 150–300 Hz,
por exemplo, a distorção pode ficar mais firme e menos embolada. Perto de
500 Hz pode perder bastante corpo. Como fica antes da saturação, também muda
a forma como os harmônicos são produzidos.

## 6. Graves — −12 a +12 dB; padrão 0 dB

**Serve para:** ajustar o peso do som depois da saturação.

**Como é feito:** um filtro shelf de graves com transição em torno de 150 Hz
aumenta ou diminui a região baixa, não apenas uma frequência isolada.

**O que ouvir:** valores positivos dão mais corpo; negativos deixam o som mais
magro. É diferente do corte de graves anterior: aqui os graves são ajustados
depois que a distorção já foi gerada. Não desfaz o efeito que eles tiveram
sobre a saturação.

## 7. Médios — −12 a +12 dB; padrão 0 dB

**Serve para:** controlar o destaque da região central do timbre.

**Como é feito:** um filtro de pico centrado em 900 Hz, Q=0,8, aumenta ou diminui
uma faixa relativamente larga ao redor dessa frequência.

**O que ouvir:** aumentar pode dar mais presença e destaque às notas; diminuir
pode produzir um som mais cavado. O resultado depende da guitarra, caixa e dos
demais controles; esses números não identificam um modelo de amplificador.

## 8. Agudos — −12 a +12 dB; padrão 0 dB

**Serve para:** ajustar o brilho e a aspereza da região alta.

**Como é feito:** um filtro shelf de agudos com transição em torno de 3 kHz
reforça ou reduz a região alta depois da saturação.

**O que ouvir:** valores positivos podem realçar palhetada e harmônicos;
negativos suavizam. Muito reforço pode tornar o ruído mais perceptível.
O filtro Brilho ainda atua depois desse controle.

## 9. Brilho — 1.500 a 9.000 Hz; padrão 6.000 Hz

**Serve para:** escolher até onde deixar passar os agudos do efeito.

**Como é feito:** um filtro passa-baixas de segunda ordem atenua progressivamente
as frequências acima do valor escolhido.

**O que ouvir:** 1,5–3 kHz deixa o som mais fechado; 6–9 kHz o mantém mais aberto,
podendo deixar mais chiado/aspereza. É diferente de Agudos: Agudos reforça ou
reduz uma região; Brilho determina onde começa a atenuação da parte alta.
Agudos muito reforçados com Brilho baixo não recuperam o conteúdo que esse
último filtro remove.

## 10. Gate de ruído — desligado ou −89 a −20 dBFS; padrão desligado

**Serve para:** baixar/silenciar a saída quando a entrada está fraca, principalmente
nos intervalos entre notas.

**Como é feito:** acompanha o envelope de pico da entrada compensada. Abre quando
ele supera o limiar e fecha abaixo de outro limiar cerca de 6 dB menor, evitando
ficar oscilando entre aberto/fechado. Há abertura de aproximadamente 1 ms,
fechamento gradual de aproximadamente 80 ms e relaxamento do detector.
Na interface, −90 significa desligado.

**O que ouvir:** −60 dBFS deixa passar sinais mais fracos que −40 dBFS.
Um limiar menos negativo reduz mais os intervalos ruidosos, mas pode cortar
notas fracas e sua cauda. Não remove o ruído que acompanha uma nota enquanto
o gate está aberto. Esse limiar não é um limiar de clipping.

## 11. Mistura de efeito — 0 a 100%; padrão 100%

**Serve para:** combinar o sinal limpo compensado com o sinal processado.

**Como é feito:** usa uma mistura linear: 0% somente limpo; 50% metade de cada
ramo; 100% somente processado. O ramo limpo recebe atraso de 12 amostras para
alinhar o atraso dos FIRs. Os filtros do ramo processado continuam tendo fase
própria, portanto a mistura também pode alterar o timbre por interação de fase.

**O que ouvir:** misturas intermediárias podem devolver definição e ataque
à execução mantendo parte da saturação. Em 0%, Drive/EQ/curva não entram na
parcela ouvida, mas Volume, Gate e proteção final continuam atuando.
Portanto 0% não equivale ao modo Bypass.

## 12. Volume de saída — −40 a 0 dB; padrão −12 dB

**Serve para:** ajustar a amplitude final sem trocar o Drive ou a curva escolhida.

**Como é feito:** multiplica o resultado da mistura por `10^(Volume/20)`.
O Gate também atua sobre a mistura. Depois há proteção em aproximadamente
±80% da escala digital.

- 0 dB: sem atenuação; não significa silêncio.
- −6 dB: aproximadamente metade da amplitude.
- −12 dB: aproximadamente um quarto.
- −20 dB: um décimo.

**O que ouvir:** permite comparar timbres com níveis próximos e evita que uma
opção pareça melhor apenas por estar mais alta. Abaixar Volume não recupera
a onda já deformada pela saturação. Se EQ/Volume fizerem a saída atingir a
proteção, haverá recorte adicional: o contador de limites do Personalizado
mostra essa condição.

## Ajustar sem se perder

Comece pelos padrões: Drive 30 dB, curva suave, dois estágios, assimetria 0,
EQ neutro, corte de graves 80 Hz, Brilho 6 kHz, Gate desligado, mistura 100%
e Volume −12 dB.

Escolha primeiro Drive/curva/estágios. Depois teste o corte de graves e o EQ,
acerte Brilho, e ajuste Volume para comparar sem grande diferença de nível.
Experimente Assimetria e Mistura separadamente; deixe o Gate para o final.

As mudanças só chegam ao pedal ao pressionar Aplicar. Os ajustes ficam em RAM
e retornam ao padrão ao reiniciar. Este guia não altera código ou binário.
