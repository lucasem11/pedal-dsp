# Investigação de engasgos na sustentação — R6, 16/11/2026

## Resultado disponível

Os engasgos persistiram com o gate desligado. O ajuste de −38 dBFS investigado em 12/11 ficou descartado como causa isolada.

A gravação contém intervalos próximos de zero, alinhados em blocos de cerca de 1 ms. A origem da descontinuidade ficou em aberto entre a transmissão do ESP32 e a captura no computador.

## Dados e inspeção da gravação

- Gravação analisada em 16/11. AAC estéreo a 44,1 kHz, com duração de 27,9336 s.
- Gravação de violão elétrico no computador. A cadeia completa de captura ficou sem registro.
- Canais muito semelhantes: correlação aproximadamente 0,9994. Análise usou o canal direito, com maior RMS; nenhum nível da gravação foi tratado como uma medida calibrada do PCM24 interno.
- Em regiões fortes, um detector simples de `abs(amostra) < 0,065` com RMS local de 30 ms acima de 0,17 encontrou 73 intervalos na faixa 0,82–1,18 ms. Esse número depende dos limiares e **não é um contador de underruns do pedal**.
- Entre 5 e 10,3 s, 20 desses intervalos alinharam-se fortemente a uma grade de aproximadamente 999,97 Hz (concentração circular ~0,995). A largura típica observada de 43–44 amostras a 44,1 kHz equivale a ~0,98–1,00 ms.
- Exemplo ilustrado: aproximadamente 6,74796–6,74893 s, enquanto o sinal vizinho permanece forte. Há transições para um patamar próximo de zero e retorno ao sinal.
- A captura anterior de menor qualidade não permitiu estabelecer a mesma assinatura com a mesma clareza; não usá-la para excluir falha na captura do PC.

![Exemplo de lacuna curta durante a sustentação](figuras/lacuna_audio_2026-11-16.png)

## Relação com o firmware e limites da hipótese

O transporte usa blocos de 48 quadros a 48 kHz: **48 / 48.000 = 1 ms**. Em `audio_engine.c`, `auto_clear_after_cb=true` mantém buffers TX já transmitidos zerados até serem preenchidos de novo. A documentação oficial e a implementação local do ESP-IDF confirmam que dados ausentes podem resultar em zeros na reprodução:

- [Guia I²S da Espressif](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/peripherals/i2s.html).
- Implementação no ESP-IDF 6.0.2: `components/esp_driver_i2s/i2s_common.c`, callback TX e `i2s_channel_write`.

O Personalizado exige FIRs, saturação interna 4× e biquads; é mais pesado que o hard clipping com ganho. Os arquivos da R6 foram compilados com a opção de depuração `-Og`, confirmada em `build/compile_commands.json`. Isso justifica investigar custo de DSP, margem dos buffers e atrasos de execução; **não comprova sobrecarga nem justifica mudar o timbre ou aumentar buffers sem medir**.

Os contadores atuais não constituem uma verificação do conteúdo de todos os buffers transmitidos. `falhas_TX` mede falhas/timeout de escrita; `fila_TX` mede overflow de uma fila do driver; `DMA` contabiliza eventos de transmissão. Um valor zero de erros não prova sozinho ausência de qualquer intervalo zerado na saída.

## Verificação offline adicional

Executada a DLL existente do C da R6 com os últimos parâmetros conhecidos, exceto gate desligado: Drive 45, dura, dois estágios, assimetria 0, aperto 20 Hz, graves −1, médios +6, agudos +2, brilho 7.200 Hz, mistura 100 e Volume −25. Esses valores são referência do relato anterior; não foram reconfirmados como o preset exato da nova gravação.

Entrada sintética de 8 s/384.000 amostras, com várias parciais em decaimento e ruído baixo: nenhum acionamento do teto final e nenhum trecho de 48 amostras quase nulas entre sinal forte. O maior trecho sob o limiar de 1e−6 FS nessa condição teve 8 amostras. Não é uma réplica do violão real nem avaliação de tempo real do ESP32, mas não reproduziu o padrão de blocos silenciosos por simples decaimento no algoritmo.

## Próxima verificação na placa

1. Com gate desligado, observar tempo máximo DSP, taxas RX/TX/DMA e evolução de falhas RX/TX/fila durante a execução; valores repetidamente acima de 1.000 µs por bloco são relevantes para a margem de processamento. Um pico isolado também pode incluir preempção e não identifica sozinho a causa.
2. Se necessário, comparar hard clipping com ganho e Personalizado pela mesma conexão de captura no PC. A assinatura de 1 ms por si só não localiza qual equipamento introduziu a lacuna.
3. Testar a guitarra mantendo os parâmetros: trocar o instrumento altera amplitude/espectro e pode alterar quando o defeito aparece; desaparecer com a guitarra não comprova que o violão estava defeituoso.
