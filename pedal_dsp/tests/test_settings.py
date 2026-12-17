"""Codec real e persistencia real sobre NVS simulada: reinicio/falhas/corrupcao."""
import ctypes as c
from pathlib import Path
import struct
import sys
import zlib

class Audio(c.Structure):
    _fields_ = [('modo',c.c_int),('limiar',c.c_uint32),('nivel',c.c_uint32)]
class Custom(c.Structure):
    _fields_ = [('v',c.c_int32*15)]
class Settings(c.Structure):
    _fields_ = [('audio',Audio),('custom',Custom)]
lib = c.CDLL(str(Path(sys.argv[1]).resolve()))
for name in ['ajustes_codificar','ajustes_decodificar']:
    getattr(lib,name).argtypes = [c.c_void_p,c.c_size_t,c.c_void_p] if name.endswith('decodificar') else [c.c_void_p,c.c_void_p,c.c_size_t]
    getattr(lib,name).restype = c.c_bool
for name in ['ajustes_store_carregar','ajustes_store_em_dia']:
    getattr(lib,name).argtypes=[c.POINTER(Settings)]
    getattr(lib,name).restype=c.c_bool
lib.ajustes_store_salvar.argtypes=[c.POINTER(Settings)]
lib.ajustes_store_disponivel.restype=c.c_bool
lib.fake_nvs_reset()
p=Settings(Audio(3,25,600),Custom((c.c_int32*15)(45,1,2,0,80,-1,6,2,7200,-90,100,-25,-3,4,5)))
buf=(c.c_ubyte*84)(); restored=Settings()
assert lib.ajustes_codificar(c.byref(p),buf,84)
assert lib.ajustes_decodificar(buf,84,c.byref(restored)) and bytes(p)==bytes(restored)
assert int.from_bytes(bytes(buf)[80:],'little')==zlib.crc32(bytes(buf)[:80])
for n in [0,83,85]:
    assert not lib.ajustes_decodificar(buf,n,c.byref(restored))
for offset in [0,4,8,30,80]:
    corrupt=(c.c_ubyte*84).from_buffer_copy(buf); corrupt[offset]^=1
    before=bytes(restored)
    assert not lib.ajustes_decodificar(corrupt,84,c.byref(restored)) and bytes(restored)==before
# CRC valido nao autoriza parametros fora da faixa ou outra versao.
for offset,value in [(4,99),(8,4),(12,0),(16,801),(20,81),(24,2)]:
    corrupt=bytearray(buf); struct.pack_into('<I',corrupt,offset,value)
    struct.pack_into('<I',corrupt,80,zlib.crc32(corrupt[:80]))
    assert not lib.ajustes_decodificar((c.c_ubyte*84).from_buffer_copy(corrupt),84,c.byref(restored))
assert lib.ajustes_store_inicializar()==0
assert not lib.ajustes_store_carregar(c.byref(restored))
assert lib.fake_nvs_writes()==0, 'boot nao deve gravar'
assert lib.ajustes_store_salvar(c.byref(p))==0
assert lib.ajustes_store_em_dia(c.byref(p))
assert lib.ajustes_store_salvar(c.byref(p))==0 and lib.fake_nvs_writes()==1
assert lib.ajustes_store_inicializar()==0
assert lib.ajustes_store_carregar(c.byref(restored)) and bytes(restored)==bytes(p)
changed=Settings.from_buffer_copy(p); changed.audio.modo=2; changed.custom.v[0]=70
for fault in [2,3,4]:
    lib.fake_nvs_fault(fault)
    assert lib.ajustes_store_salvar(c.byref(changed))!=0
    assert not lib.ajustes_store_em_dia(c.byref(changed))
    lib.fake_nvs_fault(0)
    assert lib.ajustes_store_inicializar()==0
    assert lib.ajustes_store_carregar(c.byref(restored)) and bytes(restored)==bytes(p)
assert lib.ajustes_store_salvar(c.byref(changed))==0
lib.ajustes_store_inicializar()
assert lib.ajustes_store_carregar(c.byref(restored)) and bytes(restored)==bytes(changed)
lib.fake_nvs_corrupt(); lib.ajustes_store_inicializar()
assert not lib.ajustes_store_carregar(c.byref(restored)), 'registro corrompido ignorado'
lib.fake_nvs_fault(1)
assert lib.ajustes_store_inicializar()!=0 and not lib.ajustes_store_disponivel()
assert lib.ajustes_store_salvar(c.byref(p))!=0
print('PASS: codec CRC/faixas, salvar/restaurar, sem escrita repetida, falhas NVS e registro corrompido')
