"""Testes do C real da R7, com referencias das fontes R5 e R6 arquivadas."""
import ctypes as C
import json
import math
from pathlib import Path
import random
import sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

KEYS = ['drive_db', 'curva', 'estagios', 'assimetria', 'aperto_hz', 'graves_db',
        'medios_db', 'agudos_db', 'brilho_hz', 'gate_db', 'mistura', 'volume_db',
        'entrada_graves_db', 'entrada_medios_db', 'entrada_agudos_db']
BOUNDS = [(0,80),(0,1),(1,2),(0,100),(20,500),(-12,12),(-12,12),(-12,12),
          (1500,9000),(-90,-20),(0,100),(-40,0),(-12,12),(-12,12),(-12,12)]
DEFAULTS = [30,0,1,0,80,0,0,0,6000,-90,100,-12,0,0,0]
class Custom(C.Structure):
    _fields_ = [(key,C.c_int32) for key in KEYS]
    def __init__(self, **values):
        super().__init__(*[values.get(key, value) for key,value in zip(KEYS,DEFAULTS)])
class Coef(C.Structure):
    _fields_ = [(k,C.c_float) for k in ['b0','b1','b2','a1','a2']]
class Config(C.Structure):
    _fields_ = [('p',Custom),('filtros',Coef*5)] + [(k,C.c_float) for k in
        ['ganho_estagio','bias','bias_zero','volume','mistura','gate_limiar']] + [
        ('eq_entrada',Coef*3),('eq_entrada_ativos',C.c_uint32),('eq_saida_ativos',C.c_uint32)]
class Published(C.Structure):
    _fields_ = [('config',Config),('versao',C.c_uint32)]
class Legacy(C.Structure):
    _fields_ = [('modo',C.c_int),('limiar_permil',C.c_uint32),('nivel_saida_permil',C.c_uint32)]

def values(p): return tuple(getattr(p,k) for k in KEYS)
def form(p): return '&'.join(f'{k}={getattr(p,k)}' for k in KEYS).encode()

def main():
    lib = C.CDLL(str(Path(sys.argv[1]).resolve()))
    old = C.CDLL(str(Path(sys.argv[2]).resolve()))
    def bind(name,args,ret=None):
        f=getattr(lib,name); f.argtypes=args; f.restype=ret; return f
    prep=bind('personalizado_preparar',[C.POINTER(Custom),C.POINTER(Config)],C.c_bool)
    validate=bind('personalizado_validar',[C.POINTER(Custom)],C.c_bool)
    parse=bind('personalizado_decodificar',[C.c_char_p,C.c_size_t,C.POINTER(Custom)],C.c_bool)
    fmt=bind('personalizado_formatar_json',[C.c_char_p,C.c_size_t,C.POINTER(Custom)],C.c_int)
    chain_init=bind('personalizado_cadeia_iniciar',[C.c_void_p,C.POINTER(Config)])
    render_c=bind('teste_render_cadeia',[C.c_void_p,C.c_void_p,C.c_void_p,C.c_size_t],C.c_uint32)
    motor_init=bind('personalizado_motor_iniciar',[C.c_void_p,C.POINTER(Config)])
    motor_config=bind('personalizado_motor_configurar',[C.c_void_p,C.POINTER(Config)])
    render_m=bind('teste_render_motor',[C.c_void_p,C.c_void_p,C.c_void_p,C.c_size_t])
    ctrl_init=bind('personalizado_controle_inicializar',[])
    put=bind('personalizado_controle_atualizar',[C.POINTER(Custom)],C.c_bool)
    get=bind('personalizado_controle_obter',[C.POINTER(Custom)])
    tryget=bind('personalizado_controle_tentar_obter',[C.c_uint32,C.POINTER(Published)],C.c_bool)
    size=bind('teste_tamanho_config',[],C.c_size_t)
    assert size() == C.sizeof(Config)
    assert bind('teste_tamanho_motor',[],C.c_size_t)() < 16384
    print('State bytes:',bind('teste_tamanho_motor',[],C.c_size_t)())

    p=Custom(); cfg=Config()
    assert prep(C.byref(p),C.byref(cfg))
    text=C.create_string_buffer(512)
    assert fmt(text,len(text),C.byref(p)) > 0
    assert json.loads(text.value) == dict(zip(KEYS,DEFAULTS))
    for key,(lo,hi) in zip(KEYS,BOUNDS):
        for invalid in (lo-1,hi+1):
            bad=Custom(**{key:invalid})
            assert not validate(C.byref(bad))
            assert not prep(C.byref(bad),C.byref(cfg))
    good=form(p)
    for body in (good,b'&'.join(reversed(good.split(b'&')))):
        result=Custom(drive_db=1)
        assert parse(body,len(body),C.byref(result))
        assert values(result)==values(p)
    r6_form=b'&'.join(good.split(b'&')[:12])
    result=Custom(entrada_graves_db=12,entrada_medios_db=-12)
    assert parse(r6_form,len(r6_form),C.byref(result))
    assert values(result)==values(p), 'formulario R6 deve neutralizar o novo EQ'
    for extra in (b'&entrada_graves_db=2',b'&entrada_graves_db=2&entrada_medios_db=3'):
        incomplete=r6_form+extra
        assert not parse(incomplete,len(incomplete),C.byref(result))
    for body in [b'',good+b'&x=1',good+b'&drive_db=2',good+b'&',good.rsplit(b'&',1)[0],
                 good.replace(b'drive_db=30',b'drive_db=2147483648'),
                 good.replace(b'drive_db=30',b'drive_db=3.0'),
                 good.replace(b'drive_db=30',b'drive_db=+3'),
                 good.replace(b'drive_db=30',b'drive_db='),good+b'\0',b'x'*512]:
        result=Custom(drive_db=7)
        assert not parse(body,len(body),C.byref(result)),body
        assert result.drive_db==7
    print('PASS: parametros, formulario estrito e JSON sem alterar configuracao invalida')

    ctrl_init()
    a=Custom(drive_db=5,graves_db=-12,volume_db=-30)
    b=Custom(drive_db=80,graves_db=12,volume_db=0,entrada_medios_db=12)
    assert put(C.byref(a))
    def writer():
        for i in range(3000): assert put(C.byref(a if i%2 else b))
    def reader():
        snap=Published(); version=0
        for _ in range(10000):
            if tryget(version,C.byref(snap)):
                version=snap.versao
                assert values(snap.config.p) in (values(a),values(b))
                expected=10**(snap.config.p.drive_db/(20*snap.config.p.estagios))
                assert math.isclose(snap.config.ganho_estagio,expected,rel_tol=1e-5)
    with ThreadPoolExecutor(max_workers=3) as pool:
        for future in [pool.submit(writer),pool.submit(reader),pool.submit(reader)]: future.result()
    print('PASS: publicacao concorrente coerente de parametros e coeficientes')

    # Comparacao com DLL da R5 aprovada, incluindo transicoes e mudancas de corte.
    old_init=old.audio_processador_inicializar; old_update=old.audio_processador_atualizar_parametros
    old_process=old.audio_processador_processar_amostra
    for f in (old_init,old_update): f.argtypes=[C.c_void_p,C.POINTER(Legacy)]; f.restype=None
    old_process.argtypes=[C.c_void_p,C.c_int32,C.POINTER(C.c_bool)]; old_process.restype=C.c_int32
    eng_init=bind('motor_efeitos_inicializar',[C.c_void_p,C.POINTER(Legacy)])
    eng_update=bind('motor_efeitos_atualizar',[C.c_void_p,C.POINTER(Legacy)])
    eng_process=bind('motor_efeitos_processar',[C.c_void_p,C.c_int32,C.POINTER(C.c_bool),C.POINTER(C.c_bool)],C.c_int32)
    before=C.create_string_buffer(16384); after=C.create_string_buffer(16384)
    legacy=Legacy(0,100,800); old_init(before,C.byref(legacy)); eng_init(after,C.byref(legacy))
    f1=C.c_bool(); f2=C.c_bool(); limited=C.c_bool(); rng=random.Random(20261111)
    for i in range(100000):
        if i%48==0:
            legacy=Legacy(rng.randrange(3),rng.randint(1,1000),rng.randint(0,800))
            old_update(before,C.byref(legacy)); eng_update(after,C.byref(legacy))
        slot=rng.randint(-8388608,8388607)*256
        assert old_process(before,slot,C.byref(f1))==eng_process(after,slot,C.byref(f2),C.byref(limited))
        assert f1.value==f2.value and not limited.value
    print('PASS: 100000 amostras dos modos aprovados identicas bit a bit a R5')

    def prepared(p):
        config=Config(); assert prep(C.byref(p),C.byref(config))
        for f in [*config.filtros,*config.eq_entrada]:
            assert all(math.isfinite(getattr(f,k)) for k,_ in Coef._fields_)
            assert np.max(np.abs(np.roots([1,f.a1,f.a2])))<1
        return config
    def render(p,x):
        config=prepared(p); state=C.create_string_buffer(16384); chain_init(state,C.byref(config))
        src=np.asarray(np.rint(np.asarray(x)*8388607),dtype=np.int32)
        out=np.empty_like(src)
        limits=render_c(state,src.ctypes.data,out.ctypes.data,len(src))
        assert np.max(np.abs(out.astype(np.int64)))<=6710885
        return out.astype(float)/8388608,limits
    n=np.arange(60000); t=n/48000
    sine=lambda hz,amp: amp*np.sin(2*np.pi*hz*t)
    def amplitude(y,hz):
        y=y[-48000:]; tt=np.arange(len(y))/48000
        return abs(2*np.mean(y*np.exp(-2j*np.pi*hz*tt)))

    # Referencia independente da R6: EQ novo neutro conserva o DSP aprovado
    # em um estagio, inclusive Drive, assimetria, EQ de saida e gate.
    r6=C.CDLL(str(Path(sys.argv[3]).resolve()))
    class Params6(C.Structure):
        _fields_=[(key,C.c_int32) for key in KEYS[:12]]
    class Config6(C.Structure):
        _fields_=[('p',Params6),('filtros',Coef*5)] + [(k,C.c_float) for k in
            ['ganho_estagio','bias','bias_zero','volume','mistura','gate_limiar']]
    r6.personalizado_preparar.argtypes=[C.POINTER(Params6),C.POINTER(Config6)]
    r6.personalizado_preparar.restype=C.c_bool
    r6.personalizado_cadeia_iniciar.argtypes=[C.c_void_p,C.POINTER(Config6)]
    r6.teste_render_cadeia.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_size_t]
    r6.teste_render_cadeia.restype=C.c_uint32
    for case in range(10):
        ref_p=Custom(drive_db=[0,15,30,45,60][case%5],curva=1,
            estagios=1,assimetria=(case*13)%101,aperto_hz=20 if case%2 else 80,
            graves_db=-1 if case%2 else 0,medios_db=6 if case%2 else 0,
            agudos_db=2 if case%2 else 0,brilho_hz=7200,gate_db=-90,volume_db=-25)
        p6=Params6(*values(ref_p)[:12]);c6=Config6()
        assert r6.personalizado_preparar(C.byref(p6),C.byref(c6))
        s6=C.create_string_buffer(16384);r6.personalizado_cadeia_iniciar(s6,C.byref(c6))
        source=np.asarray([rng.randint(-8388608,8388607) for _ in range(10000)],dtype=np.int32)
        out6=np.empty_like(source);r6.teste_render_cadeia(s6,source.ctypes.data,out6.ctypes.data,len(source))
        config=prepared(ref_p);s7=C.create_string_buffer(16384);chain_init(s7,C.byref(config))
        out7=np.empty_like(source);render_c(s7,source.ctypes.data,out7.ctypes.data,len(source))
        assert np.array_equal(out6,out7), ('R6 vs R7 um estagio',case,int(abs(out6.astype(np.int64)-out7).max()))
    print('PASS: 100000 amostras do Personalizado duro/um estagio identicas a R6 com EQ de entrada neutro')
    low=Custom(drive_db=0,estagios=1)
    y,_=render(low,sine(500,.0005))
    more=Custom(drive_db=30,estagios=1)
    z,_=render(more,sine(500,.0005))
    assert 29<20*np.log10(amplitude(z,500)/amplitude(y,500))<31
    soft,_=render(Custom(drive_db=24,estagios=1),sine(500,.2))
    hard,_=render(Custom(drive_db=24,estagios=1,curva=1),sine(500,.2))
    assert np.sqrt(np.mean((soft[-48000:]-hard[-48000:])**2))>.005
    soft80,_=render(Custom(drive_db=80,estagios=1),sine(500,.2))
    hard80,_=render(Custom(drive_db=80,estagios=1,curva=1),sine(500,.2))
    assert np.sqrt(np.mean((soft80[-48000:]-hard80[-48000:])**2))<.002
    amp60=amplitude(render(Custom(drive_db=60,curva=1),sine(500,.000001))[0],500)
    amp80=amplitude(render(Custom(drive_db=80,curva=1),sine(500,.000001))[0],500)
    assert abs(20*np.log10(amp80/amp60)-20)<.1
    asym,_=render(Custom(drive_db=24,estagios=1,assimetria=80),sine(500,.2))
    assert abs(np.mean(asym[-48000:]))<.0001
    assert amplitude(asym,1000)>.01*amplitude(asym,500)
    assert amplitude(soft,1000)<.001*amplitude(soft,500)
    print('PASS: drive em dB, curvas distintas, harmonicos pares e bloqueio de DC')

    for key,hz in [('graves_db',50),('medios_db',900),('agudos_db',10000)]:
        base=amplitude(render(low,sine(hz,.005))[0],hz)
        for db in (-6,6):
            p=Custom(drive_db=0,estagios=1,**{key:db})
            ratio=20*np.log10(amplitude(render(p,sine(hz,.005))[0],hz)/base)
            assert abs(ratio-db)<.5,(key,db,ratio)
    low_bright=amplitude(render(Custom(drive_db=0,estagios=1,brilho_hz=1500),sine(6000,.005))[0],6000)
    high_bright=amplitude(render(Custom(drive_db=0,estagios=1,brilho_hz=9000),sine(6000,.005))[0],6000)
    assert 20*np.log10(high_bright/low_bright)>20
    tight=amplitude(render(Custom(drive_db=0,aperto_hz=500),sine(100,.005))[0],100)
    loose=amplitude(render(Custom(drive_db=0,aperto_hz=20),sine(100,.005))[0],100)
    assert 20*np.log10(loose/tight)>20
    print('PASS: equalizacao e filtros com resposta espectral coerente')

    for key,hz in [('entrada_graves_db',30),('entrada_medios_db',800),('entrada_agudos_db',10000)]:
        base=amplitude(render(low,sine(hz,.0005))[0],hz)
        for db in (-6,6):
            p=Custom(drive_db=0,**{key:db})
            ratio=20*np.log10(amplitude(render(p,sine(hz,.0005))[0],hz)/base)
            assert abs(ratio-db)<.5,(key,db,ratio)
    tone=sine(800,.1)
    base,_=render(Custom(drive_db=24,curva=1),tone)
    pre,_=render(Custom(drive_db=24,curva=1,entrada_medios_db=-12),tone)
    post,_=render(Custom(drive_db=24,curva=1,medios_db=-12),tone)
    harmonic=lambda y: amplitude(y,2400)/amplitude(y,800)
    assert harmonic(base)>.01
    assert harmonic(pre)<harmonic(base)*.1
    assert harmonic(post)>harmonic(pre)*10
    # O ramo limpo continua fora dos EQs; ambos sao do som processado.
    raw_pre,_=render(Custom(mistura=0,volume_db=0,entrada_graves_db=12,
        entrada_medios_db=-12,entrada_agudos_db=12),tone)
    assert np.max(np.abs(raw_pre[12:]-tone[:-12]))<2/8388608
    print('PASS: EQ de entrada medido, pre/post diferentes sob saturacao e mistura limpa preservada')

    source=sine(500,.2)
    dry,_=render(Custom(mistura=0,volume_db=0,drive_db=60),source)
    assert np.max(np.abs(dry[12:]-source[:-12]))<2/8388608
    quiet=render(Custom(gate_db=-40),sine(500,.0003))[0]
    open_noise=render(Custom(),sine(500,.0003))[0]
    assert np.max(np.abs(quiet[-48000:]))==0 and amplitude(open_noise,500)>0
    loud=np.concatenate([sine(500,.1)[:24000],np.zeros(36000)])
    gated,_=render(Custom(gate_db=-50),loud)
    assert amplitude(gated[:24000],500)>.001
    assert np.max(np.abs(gated[-1000:]))==0
    _,limits=render(Custom(drive_db=60,graves_db=12,medios_db=12,agudos_db=12,volume_db=0),sine(500,.8))
    assert limits>0
    print('PASS: mistura alinhada, gate e teto de saida')

    alias,_=render(Custom(drive_db=20,estagios=1,curva=1,brilho_hz=9000),sine(5000,.2))
    raw=np.clip(sine(5000,.2)*10,-1,1)
    reduction=20*np.log10((amplitude(raw,3000)/amplitude(raw,5000))/(amplitude(alias,3000)/amplitude(alias,5000)))
    assert reduction>6,reduction
    print(f'PASS: ensaio 5kHz hard clip, alias 3kHz reduzido em {reduction:.1f} dB vs clip sem oversampling')

    state=C.create_string_buffer(16384); config=prepared(Custom()); motor_init(state,C.byref(config))
    for i in range(400):
        p=Custom(**{key:rng.choice([lo,hi,rng.randint(lo,hi)]) for key,(lo,hi) in zip(KEYS,BOUNDS)})
        config=prepared(p); motor_config(state,C.byref(config))
        source=np.array([rng.randint(-8388608,8388607) for _ in range(48)],dtype=np.int32)
        out=np.empty_like(source); render_m(state,source.ctypes.data,out.ctypes.data,len(source))
        assert np.max(np.abs(out.astype(np.int64)))<=6710885
    # Retorno dos quatro modos e recuperacao de estado apos ajustes extremos.
    assert put(C.byref(Custom()))
    for mode in [3,0,3,1,3,2]:
        eng_update(after,C.byref(Legacy(mode,20,800)))
        for _ in range(1000):
            slot=rng.randint(-8388608,8388607)*256
            value=eng_process(after,slot,C.byref(f2),C.byref(limited))
            assert -2147483648<=value<=2147483392 and value%256==0
    print('PASS: retargets durante crossfade, extremos e troca entre quatro modos')

if __name__=='__main__': main()
