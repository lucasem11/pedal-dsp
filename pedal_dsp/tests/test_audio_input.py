"""C real da entrada R9 + motor em Bypass: ganho, resposta e extremos PCM24."""
import ctypes as C
from pathlib import Path
import sys
import numpy as np

class Params(C.Structure):
    _fields_=[('modo',C.c_int),('limiar',C.c_uint32),('nivel',C.c_uint32)]

lib=C.CDLL(str(Path(sys.argv[1]).resolve()))
process=lib.audio_entrada_processar
process.argtypes=[C.c_int32]; process.restype=C.c_int32
lib.audio_controle_inicializar()
lib.personalizado_controle_inicializar()
init=lib.motor_efeitos_inicializar
init.argtypes=[C.c_void_p,C.POINTER(Params)]
effect=lib.motor_efeitos_processar
effect.argtypes=[C.c_void_p,C.c_int32,C.POINTER(C.c_bool),C.POINTER(C.c_bool)]
effect.restype=C.c_int32
state=C.create_string_buffer(16384)
init(state,C.byref(Params(0,100,800)))
cut=C.c_bool(); limited=C.c_bool()

def expected(pcm):
    return ((abs(pcm)+1)//2)*(1 if pcm>=0 else -1)*256

rng=np.random.default_rng(20261123)
for pcm in [-8388608,-8388607,-1001,-3,-2,-1,0,1,2,3,1001,8388606,8388607,
            *rng.integers(-8388608,8388608,100000)]:
    pcm=int(pcm)
    actual=process(pcm*256)
    assert actual==expected(pcm) and actual%256==0
    assert -1073741824<=actual<=1073741824
    assert effect(state,actual,C.byref(cut),C.byref(limited))==actual
    assert not cut.value and not limited.value
# LSB de preenchimento nao vira ruido de audio. Divisao C trunca para zero.
for slot in [-2147483648,-2147483647,-257,-255,255,257,2147483647]:
    assert process(slot)==expected(int(slot/256))
# Nao ha cauda, historico ou reforco de transientes/frequencias.
assert process(8388607*256)==expected(8388607)
assert all(process(0)==0 for _ in range(1000))

count=48000; n=np.arange(count); gains=[]
for hz in [20,50,100,200,500,1000,2000,3000,6000,9000,12000,18000,20000]:
    src=np.rint(1000000*np.sin(2*np.pi*hz*n/48000)).astype(np.int32)
    out=np.fromiter((process(int(x)*256)//256 for x in src),dtype=float,count=count)
    z=np.exp(-2j*np.pi*hz*n/48000)
    gain=abs(np.dot(out,z))/abs(np.dot(src,z))
    assert abs(gain-.5)<1e-6, (hz,gain)
    gains.append(gain)
spread=20*np.log10(max(gains)/min(gains))
assert spread<.0001
print(f'PASS: entrada R9, 100000 amostras + extremos, Bypass exato apos ganho 0,5; variacao 20Hz..20kHz {spread:.8f} dB; sem cauda')
