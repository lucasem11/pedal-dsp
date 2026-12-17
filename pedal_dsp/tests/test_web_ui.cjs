/* Executa o JavaScript real da pagina com DOM/fetch simulados, sem dependencias. */
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const html = fs.readFileSync(path.join(__dirname, '../main/web/index.html'), 'utf8');
const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];
const elements = new Map();
for (const match of html.matchAll(/<[^>]+\bid="([^"]+)"[^>]*>/g)) {
  assert(!elements.has(match[1]), 'id duplicado: ' + match[1]);
  elements.set(match[1], {
    value: match[0].match(/\bvalue="([^"]*)"/)?.[1] ?? '',
    hidden: /\bhidden\b/.test(match[0]), disabled: /\bdisabled\b/.test(match[0]),
    textContent: '', className: '', events: {}, style: {},
    innerHTML: '', setAttribute(name, value) { this[name] = value; },
    addEventListener(name, handler) { this.events[name] = handler; }
  });
}
const element = id => { assert(elements.has(id), 'id ausente: ' + id); return elements.get(id); };
const timers = new Map(), requests = [];
let timerId = 0;
const classes = new Set(['retro']);
const document = {hidden: false, getElementById: element, body: {classList: {
  contains(name) { return classes.has(name); },
  toggle(name,on) { if (on) classes.add(name); else classes.delete(name); }
}}};
const savedBrowser = new Map();
const context = vm.createContext({
  document, URLSearchParams, AbortController,
  localStorage: {getItem(key) { return savedBrowser.get(key) ?? null; }, setItem(key,value) { savedBrowser.set(key,value); }},
  setTimeout(handler, delay) { timers.set(++timerId, {handler, delay}); return timerId; },
  clearTimeout(id) { timers.delete(id); },
  fetch(url, options) {
    return new Promise((resolve, reject) => requests.push({url, options, resolve, reject}));
  }
});
function poll() {
  const scheduled = [...timers].find(([, timer]) => timer.delay === 2000);
  assert(scheduled, 'poll nao agendado');
  timers.delete(scheduled[0]);
  scheduled[1].handler();
}
const flush = () => new Promise(resolve => setImmediate(resolve));
const baseline = {
  firmware: 'PEDAL_R11', modo: 0, limiar_permil: 100, nivel_saida_permil: 800, audio_ativo: true,
  entrada_alerta: 0, entrada_pico_retido: 0, entrada_alerta_restante_s: 0,
  compensacao_adc_ativa: false, ganho_entrada_permil: 500,
  armazenamento_disponivel: true, config_salva: false,
  personalizado: {drive_db: 30, curva: 0, estagios: 1, assimetria: 0,
    aperto_hz: 80, graves_db: 0, medios_db: 0, agudos_db: 0,
    brilho_hz: 6000, gate_db: -90, mistura: 100, volume_db: -12,
    entrada_graves_db: 0, entrada_medios_db: 0, entrada_agudos_db: 0},
  dsp_max_us: 120, dsp_media_us: 90, blocos_lentos: 0, limites_custom: 0,
  entrada_hz: 48000, saida_hz: 48000, dma_hz: 48000,
  pico_rx_pcm24: 500000, pico_tx_pcm24: 1300000,
  falhas_rx: 0, falhas_tx: 0, fila_tx_overflow: 0, saturacoes_eq: 0,
  amostras_cortadas: 0, heap_livre: 120000, heap_minimo: 110000, uptime_s: 12
};
function respond(request, data) {
  request.resolve({ok: true, status: 200, json: async () => data});
}
function edit(id, value, event) {
  element(id).value = String(value);
  element(id).events[event]();
}

async function main() {
  for (const asset of ['eq_response.js','mobile_sliders.js'])
    vm.runInContext(fs.readFileSync(path.join(__dirname,'../main/web',asset),'utf8'), context);
  vm.runInContext(script, context);
  assert.equal(requests.length, 1);
  assert.equal(element('formFields').disabled, true);
  respond(requests.shift(), baseline);
  await flush();
  assert.equal(element('formFields').disabled, false);
  assert.equal(element('mode').value, '0');
  assert.equal(element('hardSettings').hidden, true);
  assert.equal(element('gainSettings').hidden, true);
  assert.match(element('rates').textContent, /48/);
  assert.match(element('txPeak').textContent, /FS/);
  assert.equal(element('inputStage').textContent, 'Sem compensação / ganho fixo 50%');
  assert.equal(classes.has('retro'),true);
  edit('skinSelect','simple','change');
  assert.equal(classes.has('retro'),false);
  assert.equal(savedBrowser.get('pedal-skin'),'simple');
  edit('skinSelect','retro','change');
  assert.equal(classes.has('retro'),true);
  for (const skin of ['carbon','silver','retro','simple']) {
    edit('skinSelect',skin,'change');
    assert.equal(classes.has('skin-carbon'),skin==='carbon');
    assert.equal(classes.has('skin-silver'),skin==='silver');
    assert.equal(classes.has('retro'),skin!=='simple');
    assert.equal(savedBrowser.get('pedal-skin'),skin);
    assert.equal(requests.length,0,'troca de skin nao deve enviar requisicao');
  }
  edit('skinSelect','desconhecida','change');
  assert.equal(element('skinSelect').value,'retro','valor desconhecido usa skin segura');
  assert.equal(element('resetInput').disabled,false);
  assert.match(element('inputNotice').textContent,/MARGEM/);
  assert.equal(element('saveSettings').disabled, false);
  assert.match(element('inputGraph').innerHTML, /path/);
  const initialGraph = element('inputGraph').innerHTML;

  edit('mode', 1, 'change');
  edit('threshold', 50, 'input');
  assert.equal(element('saveSettings').disabled, true);
  assert.equal(element('hardSettings').hidden, false);
  assert.equal(element('thresholdValue').textContent, '5,0%');
  poll();
  respond(requests.shift(), baseline);
  await flush();
  assert.equal(element('threshold').value, '50', 'poll apagou edicao pendente');

  // GET iniciado antes do POST pode terminar depois dele sem reverter a tela.
  poll();
  const oldGet = requests.shift();
  const applying = element('controls').events.submit({preventDefault() {}});
  const post = requests.shift();
  assert.equal(post.url, '/api/config');
  assert.equal(post.options.method, 'POST');
  assert.equal(post.options.body, 'modo=1&limiar_permil=50&nivel_saida_permil=800');
  assert.equal(element('formFields').disabled, true);
  respond(post, {...baseline, modo: 1, limiar_permil: 50, amostras_cortadas: 200});
  await applying;
  respond(oldGet, baseline);
  await flush();
  assert.equal(element('mode').value, '1');
  assert.equal(element('threshold').value, '50');
  assert.match(element('appliedMode').textContent, /original/);
  assert.equal(element('effectCuts').textContent, '200');
  assert.equal(element('formFields').disabled, false);

  edit('threshold', 25, 'input');
  const failing = element('controls').events.submit({preventDefault() {}});
  requests.shift().resolve({ok: false, status: 400});
  await failing;
  assert.equal(element('threshold').value, '25');
  assert.equal(element('formFields').disabled, false);
  assert.match(element('applyStatus').textContent, /confirmar/);

  poll();
  requests.shift().reject(new Error('offline'));
  await flush();
  assert.equal(element('connection').className, 'error');
  assert.equal(element('threshold').value, '25');

  document.hidden = true;
  poll();
  await flush();
  assert.equal(requests.length, 0, 'pagina oculta deve pausar consultas');
  document.hidden = false;
  poll();
  respond(requests.shift(), {...baseline, modo: 1, limiar_permil: 50});
  await flush();
  assert.equal(element('connection').className, '');
  assert.equal(element('threshold').value, '25', 'reconexao apagou ajuste local');
  assert.equal([...timers.values()].filter(t => t.delay === 2000).length, 1);

  edit('mode', 2, 'change');
  edit('threshold', 250, 'input');
  edit('outputLevel', 230, 'input');
  assert.equal(element('gainSettings').hidden, false);
  assert.equal(element('originalHint').hidden, true);
  assert.equal(element('outputValue').textContent, '23,0%');
  assert.match(element('gainPreview').textContent, /4,00×.*0,92×/);
  const gainedApply = element('controls').events.submit({preventDefault() {}});
  const gainedPost = requests.shift();
  assert.equal(gainedPost.options.body, 'modo=2&limiar_permil=250&nivel_saida_permil=230');
  respond(gainedPost, {...baseline, modo: 2, limiar_permil: 250, nivel_saida_permil: 230});
  await gainedApply;
  assert.match(element('appliedMode').textContent, /com ganho/);
  assert.equal(element('appliedGain').textContent, '0,92× / 23,0% FS');
  edit('outputLevel', 0, 'input');
  poll();
  respond(requests.shift(), {...baseline, modo: 2, nivel_saida_permil: 800});
  await flush();
  assert.equal(element('outputLevel').value, '0', 'poll apagou nivel de saida pendente');
  assert.match(element('gainPreview').textContent, /0,00×/);
  edit('mode', 3, 'change');
  assert.equal(element('customSettings').hidden, false);
  assert.equal(element('hardSettings').hidden, true);
  assert.equal(element('gate_dbValue').textContent, 'Desligado');
  edit('drive_db', 80, 'input');
  edit('skinSelect','silver','change');
  assert.equal(element('drive_db').value,'80','skin apagou rascunho');
  assert.equal(element('saveSettings').disabled,true,'skin alterou estado de edicao');
  edit('entrada_graves_db', -6, 'input');
  edit('entrada_medios_db', 4, 'input');
  edit('entrada_agudos_db', 3, 'input');
  assert.notEqual(element('inputGraph').innerHTML, initialGraph);
  assert.equal(requests.length, 0, 'editar EQ nao deve consultar o ESP32');
  assert.match(element('graphStatus').textContent, /Prévia/);
  edit('graves_db', -6, 'input');
  edit('agudos_db', 6, 'input');
  edit('curva', 1, 'change');
  assert.equal(element('drive_dbValue').textContent, '80 dB');
  poll();
  respond(requests.shift(), baseline);
  await flush();
  assert.equal(element('drive_db').value, '80', 'poll apagou ajuste personalizado');
  assert.equal(element('entrada_medios_db').value, '4', 'poll apagou EQ de entrada pendente');
  const customApply = element('controls').events.submit({preventDefault() {}});
  const customPost = requests.shift();
  assert.equal(customPost.url, '/api/personalizado');
  const customParams = new URLSearchParams(customPost.options.body);
  assert.equal([...customParams.keys()].length, 15);
  assert.equal(customParams.get('drive_db'), '80');
  assert.equal(customParams.get('entrada_graves_db'), '-6');
  assert.equal(customParams.get('entrada_medios_db'), '4');
  assert.equal(customParams.get('entrada_agudos_db'), '3');
  assert.equal(customParams.get('graves_db'), '-6');
  assert.equal(customParams.get('agudos_db'), '6');
  assert.equal(customParams.get('curva'), '1');
  assert.equal(customParams.has('limiar_permil'), false);
  respond(customPost, {...baseline, modo: 3, limiar_permil: 250, nivel_saida_permil: 230,
    personalizado: {...baseline.personalizado, drive_db: 80, graves_db: -6, agudos_db: 6, curva: 1,
      entrada_graves_db: -6, entrada_medios_db: 4, entrada_agudos_db: 3},
    dsp_max_us: 300, dsp_media_us: 220, blocos_lentos: 5, limites_custom: 12});
  await customApply;
  assert.equal(element('appliedMode').textContent, 'Personalizado');
  assert.match(element('appliedGain').textContent, /Drive 80 dB/);
  assert.equal(element('customLimits').textContent, '12');
  assert.match(element('dspTime').textContent, /300.*1000/);
  assert.match(element('dspAverage').textContent, /220/);
  assert.equal(element('slowBlocks').textContent, '5');
  assert.equal(element('saveSettings').disabled, false);
  const save = element('saveSettings').events.click();
  const savePost = requests.shift();
  assert.equal(savePost.url, '/api/salvar');
  assert.equal(savePost.options.method, 'POST');
  assert.equal(savePost.options.body, undefined);
  assert.equal(element('formFields').disabled, true);
  respond(savePost, {...baseline, modo: 3, config_salva: true});
  await save;
  assert.equal(element('saveSettings').disabled, true);
  assert.match(element('retentionStatus').textContent, /estão salvos/);
  // Se outro cliente aplicar algo, o poll atualiza a condicao de salvamento.
  poll();
  respond(requests.shift(), {...baseline, modo: 3});
  await flush();
  const failedSave = element('saveSettings').events.click();
  requests.shift().resolve({ok: false, status: 500});
  await failedSave;
  assert.equal(element('saveSettings').disabled, false);
  assert.match(element('applyStatus').textContent, /confirmar o salvamento/);
  edit('mode', 2, 'change');
  assert.equal(element('customSettings').hidden, true);
  assert.equal(element('threshold').value, '100');
  assert.equal(element('outputLevel').value, '800');
  element('resetCustom').events.click();
  assert.equal(element('drive_db').value, '30');
  assert.equal(element('volume_db').value, '-12');
  assert.equal(element('gate_dbValue').textContent, 'Desligado');
  assert.equal(element('estagios').value, '1');
  for (const key of ['entrada_graves_db','entrada_medios_db','entrada_agudos_db'])
    assert.equal(element(key).value, '0');
  poll();
  respond(requests.shift(), {...baseline, entrada_alerta:2, entrada_pico_retido:8388608, entrada_alerta_restante_s:8});
  await flush();
  assert.equal(element('calibration')['data-level'],'2');
  assert.equal(element('inputHeld').textContent,'100,0%');
  assert.match(element('inputNotice').textContent,/PERTO DO LIMITE/);
  assert.match(element('inputHold').textContent,/8 s/);
  assert.equal(element('drive_db').value,'30','diagnostico apagou rascunho');
  const reset=element('resetInput').events.click();
  const resetPost=requests.shift();
  assert.equal(resetPost.url,'/api/entrada/zerar');
  assert.equal(resetPost.options.body,undefined);
  respond(resetPost, baseline);
  await reset;
  assert.equal(element('calibration')['data-level'],'0');
  assert.equal(element('inputHeld').textContent,'0,0%');
  assert.equal(element('drive_db').value,'30');
  assert.equal(element('saveSettings').disabled,true,'zerar calibração perdeu rascunho');
  assert.equal(element('formFields').disabled,false);
  console.log('PASS: quatro modos, graficos, temas, medidor/alerta/reset, rascunhos, salvar/falha e rede');
}
main().catch(error => { console.error(error); process.exitCode = 1; });
