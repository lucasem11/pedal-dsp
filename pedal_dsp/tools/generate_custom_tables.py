"""Gera tabelas matematicas do modo personalizado, sem dependencias externas."""
import math
from pathlib import Path

N = 49
h = []
for i in range(N):
    t = i - (N - 1) / 2
    sinc = 1 / 6 if t == 0 else math.sin(math.pi * t / 6) / (math.pi * t)
    window = .42 - .5 * math.cos(2 * math.pi * i / (N - 1)) + .08 * math.cos(4 * math.pi * i / (N - 1))
    h.append(sinc * window)
h = [v / sum(h) for v in h]
up = [v / sum(h[p::4]) for p in range(4) for v in h[p::4]]

def array(name, values):
    return 'static const CUSTOM_TABELA_DRAM float ' + name + '[] = {\n' + '\n'.join(
        '    ' + ', '.join(f'{v:.10e}f' for v in values[i:i+6]) + ','
        for i in range(0, len(values), 6)) + '\n};\n'

text = '/* Gerado por tools/generate_custom_tables.py. FIR Blackman 49 taps, 16 kHz/192 kHz. */\n#pragma once\n'
text += '#ifdef ESP_PLATFORM\n#include "esp_attr.h"\n#define CUSTOM_TABELA_DRAM DRAM_ATTR\n#else\n#define CUSTOM_TABELA_DRAM\n#endif\n'
text += array('custom_fir_down', h)
text += array('custom_fir_up', up)
text += array('custom_tanh', [math.tanh(i / 64) for i in range(513)])
text += '#undef CUSTOM_TABELA_DRAM\n'
(Path(__file__).resolve().parents[1] / 'main/custom_tables.h').write_text(text, encoding='utf-8')
