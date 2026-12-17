# Análise do preset GP-100 — Diezel Herbert 180-watt head.prst

Análise de um preset do Valeton GP-100 em 11/11/2026.

## Identificação

- Arquivo analisado: `Diezel Herbert 180-watt head.prst`.
- Tamanho: 4.369 bytes.
- SHA256: `DDF8B9DB9E05A679236830972BAA2C717325353B2343503DE3DE1C995A6B3805`.
- Formato: XML UTF-8, raiz `GP-100`; contém um preset.
- Metadados declarados: editor 1.2.0, firmware 1.9, plataforma Windows.
- Nome interno e notas: `Diezel VH4`; estilo: `Metal`.
- Volume geral salvo: `ppVolume=53`; BPM: 120. Não interpretar o volume como ganho linear ou dB sem conhecer o mapeamento do equipamento.

O nome externo menciona Herbert, mas o conteúdo usa VH4. O manual Valeton identifica o modelo `Dizz VH` como baseado no Diezel VH4. Assim, o arquivo não comprova uma simulação do Herbert; o alvo indicado pelo conteúdo é VH4.

## Cadeia salva

Os elementos estão escritos no XML em ordem inversa à posição. A tabela abaixo usa a coordenada `x` crescente, com todos os `y=0`. Estados 1/0 são interpretados como ligado/desligado no preset salvo.

| Posição | Bloco | Modelo salvo | Estado |
|---:|---|---|---|
| 0 | PRE | COMP4 | Desligado |
| 1 | DST | Green OD | Desligado |
| 2 | AMP | Dizz VH | **Ligado** |
| 3 | NR | Gate 1 | Desligado |
| 4 | CAB | Diezel VH4 + TC | Desligado |
| 5 | EQ | EQ 1 | **Ligado** |
| 6 | MOD | Vibe | Desligado |
| 7 | DLY | Dual Echo | Desligado |
| 8 | RVB | Shimmer | Desligado |

Caminho ativo esperado: **entrada → AMP Dizz VH → EQ 1 → nível de saída**. Trata-se do estado exportado; comandos de pedal de expressão/footswitch também aparecem no XML e podem modificar o funcionamento durante o uso.

O bloco chamado DST está desligado, mas isso não implica ausência de distorção: ela pode ser produzida pelo modelo AMP de alto ganho. Não é necessário reproduzir compressor, Green OD, delay ou reverb para representar a cadeia ativa deste arquivo.

## Parâmetros efetivamente disponíveis

| Bloco ativo | Identificador | Valores salvos por índice |
|---|---:|---|
| Dizz VH | `117440613` | `params_0..6 = [65, 62, 65, 90, 44, 65, 50]` |
| EQ 1 | `16777269` | `params_0..5 = [35, 14, -1, 1, 0, 53]` |

O manual descreve controles Gain, Presence, Master, Bass, Middle e Treble para Dizz VH, e equalização de cinco bandas mais volume para Guitar EQ 1. Contudo, o XML não fornece nomes/unidades para cada `params_N`. Há sete slots preenchidos no AMP, contra seis controles descritos nessa entrada do manual. Não atribuir arbitrariamente nome a cada número nem tratar todos os slots não-65535 como controles audíveis. Confirmar o esquema específico da versão 1.9 no editor ou por exportações comparativas antes de traduzir os valores.

Para EQ 1, a sequência de cinco valores com sinal seguida por 53 é compatível com bandas e volume. A correspondência com Guitar EQ 1 e a conversão para dB/largura de banda continuam por confirmar. Se essa ordem corresponder às bandas crescentes, os dois primeiros valores positivos sugerem reforço das bandas mais baixas; isso é inferência, não curva medida.

`effectCode` identifica o modelo, não contém seu código DSP. Campos repetidos em 65535 aparentam indicar slots não utilizados; zeros finais e slots restantes não devem ser convertidos automaticamente em parâmetros. O arquivo também guarda atribuições de controles e expressão.

## O que não veio no arquivo

Não há equações de saturação, código executável, coeficientes dos filtros internos, arquitetura/pesos de rede neural ou amostras de uma resposta ao impulso. O bloco CAB guarda nome/identificador e há `ppIRNum=27`, mas nenhum conteúdo de IR está incorporado. Esse bloco está desligado no estado salvo, portanto não participa da cadeia ativa analisada.

Conclusão: este arquivo é uma configuração de algoritmos disponíveis no equipamento. Não contém um motor novo para carregar no nosso ESP32. Os algoritmos de áudio pertencem ao firmware do GP-100; o editor gerencia os ajustes.

## Possível aproximação no nosso pedal

É possível desenvolver um efeito próprio inspirado na estrutura **amplificador saturado + equalização**, aproveitando os blocos propostos. Os controles Drive/Tone/Volume são a interface; o resultado depende dos algoritmos por trás deles.

Uma arquitetura inicial leve poderia combinar filtro de entrada, ganho/Drive, um ou mais estágios de saturação com curva definida, filtros de timbre (idealmente graves/médios/agudos e eventualmente Presence), EQ posterior e Volume. É uma proposta nossa de implementação, não uma descrição inferida do interior do Dizz VH. A carga, o headroom e o aliasing precisam ser avaliados ao implementar.

Drive/Tone/Volume com uma única curva permitem criar uma distorção ajustável na direção geral desejada; não bastam para garantir o comportamento do AMP e do EQ deste preset. Valores como 65 ou 90 não têm conversão direta para nosso limiar, multiplicador ou corte de filtro.

O arquivo orienta quais funções desenvolver e quais blocos deixar desligados. Para perseguir semelhança sonora, seria útil ter o mesmo trecho limpo de guitarra e a saída do GP-100 com este preset, além de níveis de referência e informações sobre amplificador/caixa usados na audição. Sem isso, podemos propor um timbre inspirado, mas não comprovar sua proximidade.

A comparação no Pedal DSP parte do hard clipping original e do modelo com ganho pós-recorte.

## Referências

- Preset identificado pelo SHA-256 na seção de identificação.
- [Manual do GP-100, documento Valeton, entrada Dizz VH e tabela de EQ](https://device.report/m/50573e9068073c74ed3d3d6401309b334a5f5bc49bc8a574b1d5c4e33cd784dd). A cópia consultada é do firmware 2.0; o arquivo analisado declara 1.9. Não assumir correspondência de slots a partir disso.
- [Página oficial de download do manual 1.9](https://www.valeton.net/wpfd_file/gp-100_online-manual_en_firmware-v1-9-pdf/).
- [JUCE: waveshaping com ganhos antes/depois e filtragem](https://juce.com/tutorials/tutorial_dsp_convolution/).
