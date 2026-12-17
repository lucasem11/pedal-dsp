"""Monitor C: transientes, limiares, retencoes independentes e reset."""
import ctypes as C
from pathlib import Path
import sys
class State(C.Structure):
    _fields_=[('peak',C.c_uint32),('high_until',C.c_uint64),('critical_until',C.c_uint64)]
class Status(C.Structure):
    _fields_=[('level',C.c_uint32),('peak',C.c_uint32),('seconds',C.c_uint32)]
lib=C.CDLL(str(Path(sys.argv[1]).resolve()))
reset=lib.entrada_monitor_zerar; reset.argtypes=[C.POINTER(State)]
observe=lib.entrada_monitor_observar; observe.argtypes=[C.POINTER(State),C.c_uint32,C.c_uint64]
read=lib.entrada_monitor_status; read.argtypes=[C.POINTER(State),C.c_uint64];read.restype=Status
s=State();reset(C.byref(s))
def status(ms):
    r=read(C.byref(s),ms);return r.level,r.peak,r.seconds
def peak(p,ms):observe(C.byref(s),p,ms)
assert status(0)==(0,0,0)
peak(7549747,1000);assert status(1000)==(0,7549747,0)
peak(7549748,2000);assert status(2000)==(1,7549748,10)
peak(0,3000);assert status(3000)==(1,7549748,9)
assert status(11999)==(1,7549748,1)
assert status(12000)==(0,7549748,0), 'aviso expira mas pico fica para calibrar'
peak(8220835,13000);assert status(13000)[0]==1
peak(8220836,14000);assert status(14000)==(2,8220836,10)
# Um pico alto novo renova o aviso simples, sem prolongar o critico antigo.
peak(8000000,23000);assert status(23000)==(2,8220836,1)
assert status(24000)==(1,8220836,9)
assert status(33000)==(0,8220836,0)
peak(8388608,34000);assert status(34000)==(2,8388608,10)
reset(C.byref(s));assert status(35000)==(0,0,0)
peak(8388608,35001);assert status(35001)==(2,8388608,10)
# Tempo em 64 bits: nao expira incorretamente ao cruzar 2^32 milissegundos.
reset(C.byref(s));base=2**32-100
peak(8220836,base);assert status(base+9999)[0]==2
assert status(base+10000)[0]==0
peak(2**32-1,base+20000);assert status(base+20000)[1]==8388608
print('PASS: monitor de entrada, limiares 90/98%, transiente retido, expiracao independente, reset, tempo 64 bits')
