"""Diagnostico da assimetria no C real, sem alterar firmware.

Uso: python tests/analyze_asymmetry.py build/audio_host_r8.dll
Entrada sintetica apos compensacao ADC; nao e medicao fisica da PCB.
"""
import ctypes as C
import csv
from pathlib import Path
import sys
import numpy as np
from test_custom_effect import Custom, Config

lib=C.CDLL(str(Path(sys.argv[1]).resolve()))
lib.personalizado_preparar.argtypes=[C.POINTER(Custom),C.POINTER(Config)]
lib.personalizado_preparar.restype=C.c_bool
lib.personalizado_cadeia_iniciar.argtypes=[C.c_void_p,C.POINTER(Config)]
lib.teste_render_cadeia.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_size_t]
lib.teste_render_cadeia.restype=C.c_uint32
rate=48000
t=np.arange(2*rate)/rate
source=np.round(.2*8388608*np.sin(2*np.pi*500*t)).astype(np.int32)

def render(drive,curve,stages,asym):
    p=Custom(drive_db=drive,curva=curve,estagios=stages,assimetria=asym,
             aperto_hz=20,brilho_hz=9000,gate_db=-90,mistura=100,volume_db=-12)
    config=Config(); assert lib.personalizado_preparar(C.byref(p),C.byref(config))
    assert abs(config.bias-asym*.006)<1e-6, 'parametro nao chegou ao DSP'
    state=C.create_string_buffer(4096)
    lib.personalizado_cadeia_iniciar(state,C.byref(config))
    out=np.empty_like(source)
    limits=lib.teste_render_cadeia(state,source.ctypes.data,out.ctypes.data,len(source))
    assert limits==0, 'limitador final nao deve mascarar o teste'
    return out[-rate:].astype(float)/8388608

def amp(y,hz):
    return abs(np.fft.rfft(y)[hz])*2/len(y)

rows=[]; waves={}
for curve in [0,1]:
    for stages in [1,2]:
        for drive in [0,6,12,18,24,30,45,60,80]:
            y0=render(drive,curve,stages,0)
            y100=render(drive,curve,stages,100)
            diff=100*np.sqrt(np.mean((y100-y0)**2)/np.mean(y0*y0))
            h2=20*np.log10(max(1e-20,amp(y100,1000))/amp(y100,500))
            row={'curva':'suave' if curve==0 else 'dura','estagios':stages,'drive_db':drive,
                 'diferenca_rms_percent':float(diff),'h2_h1_db_assim100':float(h2),
                 'media_saida_fs':float(np.mean(y100))}
            rows.append(row)
            if stages==1 and drive in [0,18,60]: waves[(curve,drive)]=(y0,y100)

build=Path('build')
with (build/'asymmetry_r8.csv').open('w',newline='',encoding='utf-8') as stream:
    writer=csv.DictWriter(stream,fieldnames=rows[0].keys()); writer.writeheader(); writer.writerows(rows)

for curve in ['dura','suave']:
    for r in rows:
        if r['curva']==curve and r['estagios']==1:
            print(f"{curve:5} | drive={r['drive_db']:2} dB | diferenca={r['diferenca_rms_percent']:8.3f}% RMS | H2/H1={r['h2_h1_db_assim100']:8.2f} dB")

# Diagnostico com criterios que distinguem controle ativo de efeito mascarado.
hard=[r for r in rows if r['curva']=='dura' and r['estagios']==1]
assert next(r for r in hard if r['drive_db']==0)['diferenca_rms_percent']<.001
assert next(r for r in hard if r['drive_db']==18)['diferenca_rms_percent']>10
assert next(r for r in hard if r['drive_db']==60)['diferenca_rms_percent']<2
assert max(abs(r['media_saida_fs']) for r in rows)<.0001

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
fig,axes=plt.subplots(2,3,figsize=(12,6),sharex=True,sharey=True,layout='constrained')
for curve in [0,1]:
    for col,drive in enumerate([0,18,60]):
        ax=axes[curve,col]
        for y,label,color,style in zip(waves[(curve,drive)],['Assimetria 0%','Assimetria 100%'],['#076b75','#b95725'],['-','--']):
            ax.plot(np.arange(240)/48,y[:240],label=label,color=color,linestyle=style,linewidth=1.5)
        ax.set_title(('Suave' if curve==0 else 'Dura')+f' · Drive {drive} dB')
        ax.grid(alpha=.25); ax.set_ylim(-.4,.4)
        if curve==1: ax.set_xlabel('Tempo (ms)')
        if col==0: ax.set_ylabel('Saída (fração de FS)')
axes[0,0].legend(loc='upper right',fontsize=8)
fig.suptitle('Código C da R8: assimetria muda a forma, mas fica pouco visível em saturação extrema\nSenoide 500 Hz / pico 20% FS após compensação · 1 estágio · EQs neutros · Volume −12 dB',fontsize=11)
fig.savefig(build/'asymmetry_r8.png',dpi=150)
print('PASS: assimetria ativa; mascaramento com Drive extremo confirmado; sem offset DC persistente')
