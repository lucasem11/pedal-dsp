"""Gera demonstracao independente a partir da pagina real; nao entra no firmware."""
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
web = root/'main/web'
dest = root/'previews'
dest.mkdir(exist_ok=True)

demo = {
    'firmware':'PRÉVIA_R11', 'modo':3, 'limiar_permil':100, 'nivel_saida_permil':800,
    'compensacao_adc_ativa':False, 'ganho_entrada_permil':500,
    'entrada_alerta':0, 'entrada_pico_retido':6910000, 'entrada_alerta_restante_s':0,
    'audio_ativo':True, 'armazenamento_disponivel':True, 'config_salva':False,
    'personalizado':{
        'drive_db':42, 'curva':1, 'estagios':1, 'assimetria':20, 'aperto_hz':80,
        'graves_db':2, 'medios_db':-3, 'agudos_db':2, 'brilho_hz':6000,
        'gate_db':-90, 'mistura':100, 'volume_db':-18,
        'entrada_graves_db':-3, 'entrada_medios_db':4, 'entrada_agudos_db':1,
    },
    'entrada_hz':48000, 'saida_hz':48000, 'dma_hz':48000, 'pico_rx_pcm24':5270000,
    'pico_tx_pcm24':2100000, 'falhas_rx':0, 'falhas_tx':0, 'fila_tx_overflow':0,
    'saturacoes_eq':0, 'amostras_cortadas':0, 'limites_custom':0,
    'dsp_max_us':330, 'dsp_media_us':240, 'blocos_lentos':0,
    'heap_livre':120000, 'heap_minimo':110000, 'uptime_s':180,
}

html = (web/'index.html').read_text(encoding='utf-8')
for route, filename in [('/skin.css','skin.css'),('/skin-carbon.css','skin_carbon.css'),('/skin-silver.css','skin_silver.css')]:
    tag = f'<link rel="stylesheet" href="{route}">'
    assert tag in html
    html = html.replace(tag, '<style>\n'+(web/filename).read_text(encoding='utf-8')+'\n</style>')
for route, filename in [('/eq.js','eq_response.js'),('/sliders.js','mobile_sliders.js')]:
    tag = f'<script src="{route}"></script>'
    assert tag in html
    html = html.replace(tag, '<script>\n'+(web/filename).read_text(encoding='utf-8')+'\n</script>')
html = html.replace('<title>Pedal DSP</title>','<title>Pedal DSP — prévia das skins</title>')
html = html.replace("'Conectado ao pedal.'", "'Prévia local — dados simulados.'")
html = html.replace('<body class="retro">','''<body class="retro">
<aside style="margin:0 0 12px;padding:10px 14px;background:#e9f2ff;color:#183958;border:1px solid #7f9fc6;border-radius:5px;font:13px/1.5 sans-serif">
<strong>PRÉVIA INTERATIVA · DADOS SIMULADOS</strong><br>Troque a skin no seletor. Os ajustes abaixo são só demonstração: esta página não se conecta ao pedal e não processa áudio.
</aside>''')
simulator = '''<script>
(() => {
  const state = DEMO_STATE;
  const initialSkin = INITIAL_SKIN;
  try { if (initialSkin) localStorage.setItem('pedal-skin', initialSkin); } catch (_) {}
  window.fetch = async (url, options = {}) => {
    if (options.method === 'POST') {
      const values = Object.fromEntries([...new URLSearchParams(options.body || '')].map(([k,v]) => [k, Number(v)]));
      if (url === '/api/personalizado') { state.personalizado = values; state.modo = 3; state.config_salva = false; }
      else if (url === '/api/config') { Object.assign(state, values); state.config_salva = false; }
      else if (url === '/api/salvar') state.config_salva = true;
      else if (url === '/api/entrada/zerar') {
        state.entrada_alerta = 0; state.entrada_pico_retido = 0; state.entrada_alerta_restante_s = 0;
      }
      else return {ok: false, status: 404};
    } else if (url !== '/api/status') return {ok: false, status: 404};
    return {ok:true, status:200, json:async () => JSON.parse(JSON.stringify(state))};
  };
})();
</script>
'''
marker = "<script>\n'use strict';"
assert marker in html
for filename, skin in [('index.html',None),('carbon.html','carbon'),('silver.html','silver')]:
    script = simulator.replace('DEMO_STATE',json.dumps(demo,ensure_ascii=False)).replace('INITIAL_SKIN',json.dumps(skin))
    out = html.replace(marker,script+marker)
    (dest/filename).write_text(out,encoding='utf-8',newline='\n')
    print(filename, (dest/filename).stat().st_size, 'bytes')
