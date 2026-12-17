/* Resposta dos biquads reais de dsp_filters.c, Fs=48 kHz, coeficientes float32.
 * Apenas visualizacao no navegador; nao processa audio nem consulta o pedal. */
(function(root) {
  'use strict';
  const FS = 48000;
  function design(type, hz, db = 0, q = Math.fround(0.70710678)) {
    hz = Math.fround(hz); db = Math.fround(db); q = Math.fround(q);
    if (['peak', 'lowShelf', 'highShelf'].includes(type) && db === 0) return [1,0,0,0,0];
    const w = 6.283185307179586 * hz / FS, co = Math.cos(w), si = Math.sin(w);
    const A = Math.pow(10, db / 40), alpha = si / (2*q), shelf = si * Math.sqrt(2*A);
    let b0, b1, b2, a0, a1, a2;
    if (type === 'lowpass' || type === 'highpass') {
      const low = type === 'lowpass';
      b0 = (1 + (low ? -co : co))/2; b1 = (low ? 2 : -2)*b0; b2 = b0;
      a0 = 1+alpha; a1 = -2*co; a2 = 1-alpha;
    } else if (type === 'peak') {
      b0 = 1+alpha*A; b1 = -2*co; b2 = 1-alpha*A;
      a0 = 1+alpha/A; a1 = -2*co; a2 = 1-alpha/A;
    } else if (type === 'lowShelf') {
      b0 = A*((A+1)-(A-1)*co+shelf); b1 = 2*A*((A-1)-(A+1)*co);
      b2 = A*((A+1)-(A-1)*co-shelf); a0 = (A+1)+(A-1)*co+shelf;
      a1 = -2*((A-1)+(A+1)*co); a2 = (A+1)+(A-1)*co-shelf;
    } else if (type === 'highShelf') {
      b0 = A*((A+1)+(A-1)*co+shelf); b1 = -2*A*((A-1)+(A+1)*co);
      b2 = A*((A+1)+(A-1)*co-shelf); a0 = (A+1)-(A-1)*co+shelf;
      a1 = 2*((A-1)-(A+1)*co); a2 = (A+1)-(A-1)*co-shelf;
    } else throw new Error('Tipo de filtro desconhecido');
    return [b0/a0, b1/a0, b2/a0, a1/a0, a2/a0].map(Math.fround);
  }
  function response(c, hz) {
    const w = 2*Math.PI*hz/FS, co = Math.cos(w), si = Math.sin(w);
    const co2 = Math.cos(2*w), si2 = Math.sin(2*w);
    const nr = c[0]+c[1]*co+c[2]*co2, ni = -c[1]*si-c[2]*si2;
    const dr = 1+c[3]*co+c[4]*co2, di = -c[3]*si-c[4]*si2;
    return 10*Math.log10(Math.max(1e-30, (nr*nr+ni*ni)/(dr*dr+di*di)));
  }
  function filters(p, input) {
    const prefix = input ? 'entrada_' : '';
    const eq = [design('lowShelf', input ? 120 : 150, p[prefix+'graves_db']),
      design('peak', input ? 800 : 900, p[prefix+'medios_db'], 0.8),
      design('highShelf', input ? 2500 : 3000, p[prefix+'agudos_db'])];
    return {eq, total: [...eq, design(input ? 'highpass' : 'lowpass', p[input ? 'aperto_hz' : 'brilho_hz'])]};
  }
  const cascade = (list, hz) => list.reduce((db, c) => db+response(c,hz), 0);
  function points(p, input, count = 181) {
    const f = filters(p,input);
    return Array.from({length: count}, (_, i) => {
      const hz = 20*Math.pow(1000,i/(count-1));
      return {hz, eq: cascade(f.eq,hz), total: cascade(f.total,hz)};
    });
  }
  function draw(svg, p, input) {
    const samples = points(p,input), width = 520, height = 246;
    const left = 48, top = 24, plotW = 448, plotH = 182;
    const all = samples.flatMap(s => [s.eq,s.total]);
    const low = Math.min(-12, Math.floor(Math.min(...all)/12)*12);
    const high = Math.max(12, Math.ceil(Math.max(...all)/12)*12);
    const x = hz => left+Math.log10(hz/20)/3*plotW;
    const y = db => top+(high-db)/(high-low)*plotH;
    const f = n => n.toFixed(2);
    let markup = '<title>'+(input ? 'Entrada' : 'Saída')+' — resposta dos filtros em dB</title>';
    markup += '<rect x="48" y="24" width="448" height="182" fill="#fff"/>';
    const step = high-low > 60 ? 24 : 12;
    for (let db = low; db <= high; db += step) {
      markup += '<path d="M48 '+f(y(db))+' H496" stroke="'+(db === 0 ? '#89959c' : '#e1e6e8')+'"/>';
      markup += '<text x="40" y="'+f(y(db)+5)+'" text-anchor="end">'+(db > 0 ? '+' : '')+db+'</text>';
    }
    for (const hz of [20,100,1000,10000,20000]) {
      markup += '<path d="M'+f(x(hz))+' 24 V206" stroke="#e1e6e8"/>';
      markup += '<text x="'+f(x(hz))+'" y="228" text-anchor="middle">'+(hz >= 1000 ? hz/1000+'k' : hz)+'</text>';
    }
    for (const [key, color, dash] of [['eq','#667780','6 5'],['total',input ? '#076b75' : '#7d4720','']]) {
      const d = samples.map((s,i) => (i ? 'L' : 'M')+f(x(s.hz))+' '+f(y(s[key]))).join(' ');
      markup += '<path d="'+d+'" fill="none" stroke="'+color+'" stroke-width="2.5" stroke-dasharray="'+dash+'"/>';
    }
    markup += '<text x="8" y="15">dB</text><text x="487" y="244">Hz</text>';
    svg.setAttribute('viewBox','0 0 '+width+' '+height);
    svg.innerHTML = markup;
  }
  const api = {design,response,filters,cascade,points,draw};
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  root.PedalEQ = api;
})(globalThis);
