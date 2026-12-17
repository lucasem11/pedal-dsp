"""Compara modelo JavaScript com coeficientes C do firmware, inclusive extremos."""
import ctypes as c
import json
import subprocess
import sys
from pathlib import Path
import numpy as np
class Coef(c.Structure):
    _fields_=[(n,c.c_float) for n in ['b0','b1','b2','a1','a2']]
lib=c.CDLL(str(Path(sys.argv[1]).resolve()))
lib.dsp_biquad_projetar.argtypes=[c.c_int,c.c_float,c.c_float,c.c_float]
lib.dsp_biquad_projetar.restype=Coef
cases=[]
for kind in range(5):
    frequencies = [20,80,500,1500,6000,9000] if kind < 2 else [120,150,800,900,2500,3000]
    for hz in frequencies:
        for db in ([-12,-6,0,6,12] if kind>=2 else [0]):
            cases.append([kind,hz,db,0.8 if kind==2 else 0.70710678])
source = """
const eq=require('./main/web/eq_response.js');
const cases=JSON.parse(process.argv[1]);
const types=['lowpass','highpass','peak','lowShelf','highShelf'];
const frequencies=Array.from({length:300},(_,i)=>20*Math.pow(1000,i/299));
console.log(JSON.stringify(cases.map(([t,hz,db,q])=>{
  const c=eq.design(types[t],hz,db,q);
  return {c,response:frequencies.map(f=>eq.response(c,f))};
})));
"""
coeffs=json.loads(subprocess.check_output(['node','-e',source,json.dumps(cases)],text=True))
maxerr=0
f=np.geomspace(20,20000,300); z=np.exp(-2j*np.pi*f/48000)
def response(coef):
    b0,b1,b2,a1,a2=coef
    return 20*np.log10(np.abs((b0+b1*z+b2*z*z)/(1+a1*z+a2*z*z)))
for case,result in zip(cases,coeffs):
    js=result['c']
    coef=lib.dsp_biquad_projetar(*case)
    firmware=[getattr(coef,n) for n,_ in Coef._fields_]
    error=float(np.max(np.abs(np.array(result['response'])-response(firmware))))
    maxerr=max(maxerr,error)
    assert error<0.003, (case,error)
print(f'PASS: {len(cases)} filtros JS vs C, 300 frequencias/filtro; erro maximo {maxerr:.8f} dB')
