# Calibração de entrada e skin — PEDAL_R10

Na R11 o botão Visual simples foi substituído pelo seletor de quatro skins,
com novas opções Carbono azul e Prata clássica. Veja a [prévia da R11](../previews/LEIA-ME.md). Monitor e processamento descritos aqui foram preservados.

## Nova placa

O divisor de entrada da V3 usa 3,3 kΩ em série e 2,7 kΩ para GND.
A relação sem carga muda de 1,5/(3,3+1,5)=0,3125 para 2,7/(3,3+2,7)=0,45.
São 1,44 vezes a amplitude (+3,17 dB), enquanto o circuito permanecer linear.
A carga real do módulo modifica essa relação. Aproveitar mais a escala do
ADC pode ajudar a captura, mas não comprova ganho equivalente de bits efetivos/SNR.

Não requer recalcular o firmware: o software recebe PCM24 nos mesmos GPIOs
e mantém o ganho digital 0,5. Ajuste novamente o ganho analógico para a nova
placa. A estimativa de atuação dos diodos na V3 é de **3,6–4,2 Vpp**. O pico de 23% FS foi observado em uma revisão anterior.

O PCM1808 especifica 3 Vpp de escala completa em VINL/VINR para VCC=5 V.
Esse valor refere-se ao CI, não necessariamente ao jack ou LIN do módulo.
Pode haver saturação do ADC antes de os diodos limitarem. Fonte primária:
[TI, datasheet PCM1808, seção 6.3](https://www.ti.com/lit/ds/symlink/pcm1808.pdf).

## Usar o painel de calibração

1. Comece com ganho analógico baixo e selecione Bypass → Aplicar.
2. Clique **Zerar aviso e pico**.
3. Toque as cordas com força ou aplique a senoide de bancada, observando os
   maiores picos, e aumente o ganho gradualmente. Aguarde as janelas de leitura.
4. Ao aparecer **ENTRADA ALTA**, reduza ganho. **PERTO DO LIMITE** indica margem
   ainda menor. Confira simultaneamente VINL/LOUT com osciloscópio e mantenha
   folga para picos mais fortes do que os do ensaio.

**Pico recente:** maior módulo PCM24 na última janela de aproximadamente 1 s.
A página atualiza a cada 2 s, por isso não é um VU instantâneo nem mostra
todas as janelas separadamente.

**Maior pico desde zerar:** registra o maior pico visto pelo diagnóstico desde
o boot/reset manual, inclusive quando a página não estava aberta. Mostra
também margem em dB: 50% = aproximadamente 6,02 dB de margem; 90% = 0,92 dB;
98% = 0,18 dB. dBFS usa a escala digital recebida, antes do ganho 0,5.

**Avisos:** nível 1 a partir de 90% FS, nível 2 a partir de 98% FS. Cada nível
tem retenção própria de 10 s após o resumo que o detectou. Novo pico apenas
alto não prolonga indefinidamente um aviso crítico antigo. Assim, um transiente
curto pode ser visto depois. A amostra foi capturada pela janela de pico, mesmo
que não coincida com a consulta HTTP. Resolução temporal do diagnóstico/página
acrescenta atraso de ~1–3 s; o aviso não é uma proteção imediata por amostra.

**Zerar aviso e pico:** limpa o histórico em RAM sem gravação flash ou pausa de
áudio. Um pico alto presente na janela ainda em coleta ou um novo pico pode
reativar o aviso no próximo resumo. O aviso expira sozinho; o maior pico fica
memorizado até esse reset ou desligar. Isso não apaga configurações dos efeitos.

Este detector não afirma que houve clipping: avisa proximidade à escala do
ADC. Amplificador, proteção e outros estágios podem distorcer abaixo dela,
e isso exige observação analógica. Não existe AGC, ajuste automático de ganho
nem medição de tensão física inferida sem calibração. Corte intencional do
efeito não acende esse alerta, pois ele usa o RX anterior ao efeito.

## Visual retrô

A skin combina painel metálico escuro, mostradores ciano, valores laranja,
botões/sliders azuis e gráficos escuros, inspirada nas referências Winamp.
Continua local em http://192.168.4.1, sem internet. Usa apenas CSS e os SVGs
dos gráficos existentes, sem imagens, fontes externas ou bibliotecas novas.

**Visual simples** alterna para o estilo claro. Essa preferência é guardada
no navegador (`localStorage`), não na flash do pedal; outro celular pode usar
outro tema. Se o navegador bloquear armazenamento, a troca ainda funciona na
sessão. Se o CSS extra não carregar, o estilo básico embutido permanece usável.
Diagnóstico detalhado abre/fecha pelo título. Deslize na vertical sobre sliders
para rolar e na horizontal para ajustar, como nas versões anteriores.

## Implementação e testes

Áudio mantém a mesma rotina da R9: picos RX já eram calculados e publicados.
`input_monitor.c` recebe esses picos somente no CPU0. Não foi acrescentada
operação por amostra/bloco nem acesso à rede/flash na tarefa de áudio.
`diagnostico_obter` atualiza apenas o estado derivado dos tempos monotônicos;
reset e leitura usam a mesma proteção curta do resumo existente.

Testes C cobrem limiares exatos, pico breve, expiração, níveis independentes,
reset, retomada após reset e tempo de 64 bits. Regressões dos efeitos/entrada,
NVS simulada, protocolo e EQs passaram. Testes do JS e Chromium desktop/mobile
emulado cobrem tema e retenção, medidor/aviso/reset, rascunhos, gráficos,
Aplicar/Salvar, mouse/teclado e gestos. São testes no computador, não validação
de carga temporal real ou uso na nova PCB. Binário/espaço: veja README/contexto.
