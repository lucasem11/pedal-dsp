"""Verifica o C real da compensacao, compilado como DLL/shared library.

Uso: python tests/test_adc_compensation.py build/adc_compensation_host.dll
Precisa somente de numpy no host; nao depende do ESP-IDF nem duplica o DSP.
"""

import ctypes
import math
import sys
from pathlib import Path

import numpy as np


FS = 48000
PCM_MAX = 8388607
PCM_MIN = -8388608
MEDIDAS = [
    (50, 2571238), (100, 2449746), (200, 1914059), (300, 1492067),
    (400, 1202286), (500, 1006368), (1000, 534147), (2000, 275257),
    (3000, 186866), (4000, 141409), (5000, 114503), (6000, 96244),
]


class Estado(ctypes.Structure):
    _fields_ = [(name, ctypes.c_int32) for name in (
        "entrada_anterior", "filtro_x1", "filtro_x2", "filtro_y1", "filtro_y2"
    )]


def main():
    lib = ctypes.CDLL(str(Path(sys.argv[1]).resolve()))
    reset = lib.adc_compensacao_reiniciar
    reset.argtypes = [ctypes.POINTER(Estado)]
    reset.restype = None
    process = lib.adc_compensacao_processar
    process.argtypes = [ctypes.POINTER(Estado), ctypes.c_int32,
                       ctypes.POINTER(ctypes.c_bool)]
    process.restype = ctypes.c_int32

    state = Estado()
    clipped = ctypes.c_bool()

    def run(samples):
        out = np.empty(len(samples), dtype=np.float64)
        clips = 0
        for i, sample in enumerate(samples):
            value = process(ctypes.byref(state), int(sample) * 256,
                            ctypes.byref(clipped))
            assert value % 256 == 0, "padding PCM24 incorreto"
            assert PCM_MIN * 256 <= value <= PCM_MAX * 256
            out[i] = value // 256
            clips += clipped.value
        return out, clips

    # Usa as amplitudes efetivamente medidas, e mede a fundamental da saida
    # por DFT. Nao replica coeficientes nem a equacao do filtro em Python.
    warmup, count = 960, 4800
    n = np.arange(warmup + count)
    results = []
    print("Hz, pico_RX_medido, amplitude_TX_fundamental, clips")
    for freq, amplitude in MEDIDAS:
        reset(ctypes.byref(state))
        phase = 2 * np.pi * freq * n / FS
        wave = np.rint(amplitude * np.sin(phase)).astype(np.int32)
        out, clips = run(wave)
        selected = out[warmup:]
        fundamental = 2 * abs(np.sum(selected * np.exp(-1j * phase[warmup:]))) / count
        assert clips == 0, f"seno de calibracao recortado em {freq} Hz"
        results.append(fundamental)
        print(f"{freq}, {amplitude}, {fundamental:.0f}, {clips}")

    spread = 20 * math.log10(max(results) / min(results))
    assert spread < 1.0, f"variacao 50 Hz-6 kHz excessiva: {spread:.3f} dB"
    assert 1.2e6 < min(results) < max(results) < 1.5e6

    # Resposta impulsiva do C: estabilidade, ganho de DC e limite de reforco.
    reset(ctypes.byref(state))
    impulse = np.zeros(4096, dtype=np.int32)
    impulse[0] = 200000
    response, clips = run(impulse)
    assert clips == 0
    assert np.max(np.abs(response[-100:])) <= 2, "filtro nao assentou"
    spectrum = abs(np.fft.rfft(response, n=131072)) / impulse[0]
    assert abs(spectrum[0] - 0.5) < 0.002
    assert max(spectrum) < 15.2, "ganho acima do limite de projeto"
    assert spectrum[-1] < 0.002, "reforco indevido em Nyquist"

    # Saturacao deve recortar, nunca dar wraparound. Testa os dois extremos
    # PCM24, passos e sequencias de estresse com o filtro de faixa estendida.
    for sample, expected in ((PCM_MAX, PCM_MAX * 256), (PCM_MIN, PCM_MIN * 256)):
        reset(ctypes.byref(state))
        value = process(ctypes.byref(state), sample * 256, ctypes.byref(clipped))
        assert clipped.value and value == expected
        settled, _ = run(np.full(2000, sample, dtype=np.int32))
        assert abs(settled[-1] - sample / 2) <= 2
        tail, _ = run(np.zeros(2000, dtype=np.int32))
        assert max(abs(tail[-100:])) <= 2

    rng = np.random.default_rng(20261019)
    stress = [
        np.tile(np.array([PCM_MIN, PCM_MAX], dtype=np.int32), 25000),
        rng.integers(PCM_MIN, PCM_MAX + 1, 100000, dtype=np.int32),
    ]
    for samples in stress:
        reset(ctypes.byref(state))
        _, clips = run(samples)
        assert clips > 0, "estimulo de sobrecarga deveria sinalizar recorte"
        tail, _ = run(np.zeros(2000, dtype=np.int32))
        assert max(abs(tail[-100:])) <= 2

    print(f"PASS: variacao prevista = {spread:.3f} dB; "
          f"ganho maximo = {max(spectrum):.3f}x; saturacao/estabilidade OK")


if __name__ == "__main__":
    main()
