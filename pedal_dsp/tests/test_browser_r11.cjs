/* Teste real opcional com Playwright: PLAYWRIGHT_PATH pode indicar a instalacao. */
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {pathToFileURL} = require('node:url');
const {chromium} = require(process.env.PLAYWRIGHT_PATH || 'playwright');
const root = path.join(__dirname,'../main/web');
const defaults = {drive_db:30,curva:0,estagios:1,assimetria:0,aperto_hz:80,
  graves_db:0,medios_db:0,agudos_db:0,brilho_hz:6000,gate_db:-90,mistura:100,
  volume_db:-12,entrada_graves_db:0,entrada_medios_db:0,entrada_agudos_db:0};
let state = {firmware:'PEDAL_R11',modo:3,limiar_permil:100,nivel_saida_permil:800,
  compensacao_adc_ativa:false,ganho_entrada_permil:500,
  entrada_alerta:0,entrada_pico_retido:6000000,entrada_alerta_restante_s:0,
  audio_ativo:true, armazenamento_disponivel:true,config_salva:false,personalizado:{...defaults},
  entrada_hz:48000,saida_hz:48000,dma_hz:48000,pico_rx_pcm24:400000,pico_tx_pcm24:2500000,
  falhas_rx:0,falhas_tx:0,fila_tx_overflow:0,saturacoes_eq:0,amostras_cortadas:100,
  limites_custom:0,dsp_max_us:330,dsp_media_us:240,blocos_lentos:0,heap_livre:120000,heap_minimo:110000,uptime_s:30};
const errors=[];
async function main() {
  const browser=await chromium.launch({headless:true,executablePath:process.env.BROWSER_EXECUTABLE || undefined});
  try {
    const context=await browser.newContext({viewport:{width:1400,height:1100},deviceScaleFactor:1});
    let posts=0;
    await context.route('http://pedal.test/**', async route=>{
      const req=route.request(), url=new URL(req.url());
      if (url.pathname.startsWith('/api/')) {
        if (req.method()==='POST') {
          ++posts;
          if (url.pathname==='/api/salvar') state.config_salva=true;
          else if (url.pathname==='/api/entrada/zerar') {
            state.entrada_alerta=0;state.entrada_pico_retido=0;state.entrada_alerta_restante_s=0;
          }
          else if (url.pathname==='/api/personalizado') {
            state.personalizado=Object.fromEntries([...new URLSearchParams(req.postData())].map(([k,v])=>[k,Number(v)]));
            state.modo=3; state.config_salva=false;
          }
        }
        return route.fulfill({json:state});
      }
      const file = {'/':'index.html','/eq.js':'eq_response.js','/sliders.js':'mobile_sliders.js','/skin.css':'skin.css','/skin-carbon.css':'skin_carbon.css','/skin-silver.css':'skin_silver.css'}[url.pathname];
      return route.fulfill({status:file?200:404,body:file?fs.readFileSync(path.join(root,file)):Buffer.from(''),
        contentType:url.pathname==='/'?'text/html':url.pathname.endsWith('.css')?'text/css':'application/javascript'});
    });
    const page=await context.newPage();
    page.on('pageerror', error=>errors.push(error.message));
    await page.goto('http://pedal.test/');
    await page.locator('#formFields').waitFor({state:'visible'});
    await page.waitForFunction(()=>!document.getElementById('formFields').disabled);
    assert.equal(await page.locator('body').getAttribute('class'),'retro');
    assert.equal(await page.locator('body').evaluate(e=>getComputedStyle(e).colorScheme),'dark');
    assert(await page.locator('#inputGraph path').count()>4);
    const before=await page.locator('#inputGraph').innerHTML();
    await page.locator('#entrada_medios_db').fill('6');
    assert.notEqual(await page.locator('#inputGraph').innerHTML(),before);
    assert.equal(posts,0,'grafico nao envia POST ao editar');
    await page.locator('#apply').click();
    await page.waitForFunction(()=>document.getElementById('applyStatus').textContent==='Configuração aplicada.');
    await page.locator('#saveSettings').click();
    await page.waitForFunction(()=>document.getElementById('applyStatus').textContent==='Modo e ajustes salvos.');
    assert.equal(posts,2);
    await page.locator('#skinSelect').selectOption('simple');
    assert.equal(await page.locator('body').evaluate(e=>e.classList.contains('retro')),false);
    await page.reload();
    await page.waitForFunction(()=>!document.getElementById('formFields').disabled);
    assert.equal(await page.locator('body').evaluate(e=>e.classList.contains('retro')),false,'tema simples retentivo no navegador');
    for (const skin of ['carbon','silver','retro','simple']) {
      await page.locator('#skinSelect').selectOption(skin);
      await page.reload();
      await page.waitForFunction(()=>!document.getElementById('formFields').disabled);
      assert.equal(await page.locator('#skinSelect').inputValue(),skin,'skin retida');
      assert.equal(await page.locator('body').evaluate(e=>e.classList.contains('skin-carbon')),skin==='carbon');
      assert.equal(await page.locator('body').evaluate(e=>e.classList.contains('skin-silver')),skin==='silver');
      if (skin==='silver') assert.equal(await page.locator('body').evaluate(e=>getComputedStyle(e).colorScheme),'light');
    }
    assert.equal(posts,2,'troca de skin nao grava nem aplica audio');
    await page.locator('#skinSelect').selectOption('retro');
    state.entrada_alerta=2;state.entrada_pico_retido=8388608;state.entrada_alerta_restante_s=9;
    await page.waitForFunction(()=>document.getElementById('calibration').dataset.level==='2');
    await page.locator('#entrada_graves_db').fill('3');
    await page.locator('#resetInput').click();
    await page.waitForFunction(()=>document.getElementById('calibration').dataset.level==='0');
    assert.equal(await page.locator('#entrada_graves_db').inputValue(),'3','reset nao apaga rascunho');
    await page.locator('#entrada_graves_db').fill('0');
    await page.locator('#entrada_graves_db').focus();
    await page.keyboard.press('ArrowRight');
    assert.equal(await page.locator('#entrada_graves_db').inputValue(),'1','teclado preservado');
    const slider=await page.locator('#drive_db').boundingBox();
    await page.mouse.click(slider.x+slider.width*.7,slider.y+slider.height/2);
    assert(Number(await page.locator('#drive_db').inputValue())>45,'mouse preservado');

    const mobileContext=await browser.newContext({viewport:{width:390,height:844},deviceScaleFactor:1,isMobile:true,hasTouch:true});
    await mobileContext.route('http://pedal.test/**', async route=>{
      const url=new URL(route.request().url());
      if (url.pathname.startsWith('/api/')) return route.fulfill({json:state});
      const file={'/':'index.html','/eq.js':'eq_response.js','/sliders.js':'mobile_sliders.js','/skin.css':'skin.css','/skin-carbon.css':'skin_carbon.css','/skin-silver.css':'skin_silver.css'}[url.pathname];
      return route.fulfill({status:file?200:404,body:file?fs.readFileSync(path.join(root,file)):Buffer.from(''),
        contentType:url.pathname==='/'?'text/html':url.pathname.endsWith('.css')?'text/css':'application/javascript'});
    });
    const phone=await mobileContext.newPage();
    phone.on('pageerror',error=>errors.push(error.message));
    await phone.goto('http://pedal.test/');
    await phone.waitForFunction(()=>!document.getElementById('formFields').disabled);
    assert(await phone.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'sem overflow horizontal');
    for (const skin of ['carbon','silver','retro','simple']) {
    await phone.locator('#skinSelect').selectOption(skin);
    await phone.locator('#entrada_graves_db').fill('0');
    assert(await phone.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),skin+' sem overflow horizontal');
    await phone.locator('#entrada_graves_db').scrollIntoViewIfNeeded();
    const box=await phone.locator('#entrada_graves_db').boundingBox();
    const client=await mobileContext.newCDPSession(phone);
    const touch=(type,x,y)=>client.send('Input.dispatchTouchEvent',{type,touchPoints:type==='touchEnd'?[]:[{x,y,id:1}]});
    const x=box.x+box.width/2, y=box.y+box.height/2;
    const value=await phone.locator('#entrada_graves_db').inputValue();
    const scroll=await phone.evaluate(()=>scrollY);
    await touch('touchStart',x,y);
    for(let i=1;i<=10;i++) { await touch('touchMove',x+2,y-i*12); await phone.waitForTimeout(20); }
    await touch('touchEnd',x+2,y-120);
    await phone.waitForTimeout(450);
    assert.equal(await phone.locator('#entrada_graves_db').inputValue(),value,'rolagem vertical nao muda ajuste');
    assert(await phone.evaluate(()=>scrollY)>scroll+30,'pagina deve rolar a partir do slider');
    await phone.locator('#entrada_graves_db').scrollIntoViewIfNeeded();
    const horizontal=await phone.locator('#entrada_graves_db').boundingBox();
    const hx=horizontal.x+horizontal.width/2, hy=horizontal.y+horizontal.height/2;
    await touch('touchStart',hx,hy);
    for(let i=1;i<=8;i++) { await touch('touchMove',hx+i*8,hy); await phone.waitForTimeout(20); }
    await touch('touchEnd',hx+64,hy);
    await phone.waitForTimeout(450);
    assert(Number(await phone.locator('#entrada_graves_db').inputValue())>Number(value),'arraste horizontal altera');
    const after=await phone.locator('#entrada_graves_db').inputValue();
    await phone.touchscreen.tap(horizontal.x+horizontal.width*.2,hy);
    await phone.waitForTimeout(450);
    assert.equal(await phone.locator('#entrada_graves_db').inputValue(),after,'toque no trilho nao salta valor');
    }
    await phone.locator('#skinSelect').selectOption('simple');
    assert(await phone.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'tema simples mobile sem overflow');
    const fallback=await context.newPage();
    await fallback.route('**/*.css',route=>route.abort());
    fallback.on('pageerror',error=>errors.push(error.message));
    await fallback.goto('http://pedal.test/');
    await fallback.waitForFunction(()=>!document.getElementById('formFields').disabled);
    assert.equal(await fallback.locator('body').evaluate(e=>getComputedStyle(e).backgroundImage),'none','CSS ausente deve manter visual basico funcional');
    await fallback.locator('#drive_db').fill('45');
    assert.match(await fallback.locator('#drive_dbValue').innerText(),/45/);
    // Valores de pico nas bordas continuam finitos e nao quebram o medidor.
    state.pico_rx_pcm24=8388608; state.entrada_pico_retido=8388608;
    await fallback.waitForFunction(()=>document.getElementById('inputPeak').textContent==='100,0%');
    assert.equal(await fallback.locator('#inputDb').innerText(),'0,0 dBFS · janela de ~1 s');

    // A previa e uma pagina unica local, com os estilos reais e dados simulados.
    for (const skin of ['carbon','silver']) {
      const demo=await context.newPage();
      const network=[];
      demo.on('pageerror',error=>errors.push(error.message));
      demo.on('request',req=>{if(/^https?:/.test(req.url()))network.push(req.url());});
      await demo.goto(pathToFileURL(path.join(__dirname,'../previews',skin+'.html')).href);
      await demo.waitForFunction(()=>!document.getElementById('formFields').disabled);
      assert.equal(await demo.locator('#skinSelect').inputValue(),skin);
      assert.match(await demo.locator('aside').innerText(),/DADOS SIMULADOS/);
      assert.match(await demo.locator('#audioState').textContent(),/PRÉVIA_R11/);
      await demo.screenshot({path:path.join(__dirname,'../previews',skin+'-desktop.png'),fullPage:true});
      await demo.screenshot({path:path.join(__dirname,'../previews',skin+'-preview.png'),fullPage:false});
      await demo.locator('#drive_db').fill('48');
      await demo.locator('#apply').click();
      await demo.waitForFunction(()=>document.getElementById('applyStatus').textContent==='Configuração aplicada.');
      assert.match(await demo.locator('#appliedGain').textContent(),/Drive 48/);
      assert.deepEqual(network,[],'previa nao deve acessar internet/pedal');
      const phoneDemo=await mobileContext.newPage();
      phoneDemo.on('pageerror',error=>errors.push(error.message));
      await phoneDemo.goto(pathToFileURL(path.join(__dirname,'../previews',skin+'.html')).href);
      await phoneDemo.waitForFunction(()=>!document.getElementById('formFields').disabled);
      assert(await phoneDemo.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),skin+' offline mobile sem overflow');
      await phoneDemo.screenshot({path:path.join(__dirname,'../previews',skin+'-mobile.png'),fullPage:true});
    }
    assert.deepEqual(errors,[]);
    console.log('PASS: quatro skins/retencao, gestos mobile nas quatro, controles/alertas e previas HTML locais independentes');
  } finally { await browser.close(); }
}
main().catch(error=>{console.error(error);process.exitCode=1;});
