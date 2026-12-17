"""Testa controle, protocolo e DSP C reais: python ... build/audio_host.dll."""
import ctypes as C
import random
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


class Params(C.Structure):
    _fields_ = [('modo', C.c_int), ('limiar_permil', C.c_uint32),
                ('nivel_saida_permil', C.c_uint32)]

    def __init__(self, modo=0, limiar=100, nivel=800):
        super().__init__(modo, limiar, nivel)


class Processor(C.Structure):
    _fields_ = [(n, C.c_int32) for n in (
        'limite_atual', 'limite_alvo', 'passo_limite',
        'mistura_atual_q15', 'mistura_alvo_q15',
        'mistura_ganho_atual_q15', 'mistura_ganho_alvo_q15',
        'ganho_atual_q20', 'ganho_alvo_q20', 'passo_ganho',
        'nivel_atual', 'nivel_alvo', 'passo_nivel')]


class Equalizer(C.Structure):
    _fields_ = [(n, C.c_int32) for n in (
        'entrada_anterior', 'filtro_x1', 'filtro_x2', 'filtro_y1', 'filtro_y2')]


def main():
    lib = C.CDLL(str(Path(sys.argv[1]).resolve()))
    lib.audio_controle_inicializar.argtypes = []
    lib.audio_controle_inicializar.restype = None
    get = lib.audio_controle_obter
    get.argtypes, get.restype = [C.POINTER(Params)], None
    put = lib.audio_controle_atualizar
    put.argtypes, put.restype = [C.POINTER(Params)], C.c_bool
    parse = lib.controle_decodificar_formulario
    parse.argtypes = [C.c_char_p, C.c_size_t, C.POINTER(Params)]
    parse.restype = C.c_bool
    init = lib.audio_processador_inicializar
    update = lib.audio_processador_atualizar_parametros
    for fn in (init, update):
        fn.argtypes, fn.restype = [C.POINTER(Processor), C.POINTER(Params)], None
    process = lib.audio_processador_processar_amostra
    process.argtypes = [C.POINTER(Processor), C.c_int32, C.POINTER(C.c_bool)]
    process.restype = C.c_int32
    eq_reset = lib.adc_compensacao_reiniciar
    eq_reset.argtypes, eq_reset.restype = [C.POINTER(Equalizer)], None
    eq_process = lib.adc_compensacao_processar
    eq_process.argtypes = [C.POINTER(Equalizer), C.c_int32, C.POINTER(C.c_bool)]
    eq_process.restype = C.c_int32

    lib.audio_controle_inicializar()
    p = Params()
    get(C.byref(p))
    assert (p.modo, p.limiar_permil, p.nivel_saida_permil) == (0, 100, 800)
    for invalid in (Params(4, 100), Params(-1, 100), Params(1, 0),
                    Params(1, 1001), Params(2, 100, 801)):
        assert not put(C.byref(invalid))
        get(C.byref(p))
        assert (p.modo, p.limiar_permil, p.nivel_saida_permil) == (0, 100, 800)
    assert not put(None)

    for body, expected in [(b'modo=0&limiar_permil=100', (0, 100)),
                           (b'limiar_permil=1&modo=1', (1, 1)),
                           (b'modo=1&limiar_permil=1000', (1, 1000))]:
        assert parse(body, len(body), C.byref(p))
        assert (p.modo, p.limiar_permil) == expected
        assert p.nivel_saida_permil == 800  # API R4 preservada.
    for body, expected in [
        (b'modo=2&limiar_permil=250&nivel_saida_permil=230', (2, 250, 230)),
        (b'nivel_saida_permil=0&limiar_permil=1&modo=2', (2, 1, 0)),
        (b'modo=2&limiar_permil=100', (2, 100, 800)),
        (b'modo=3&limiar_permil=100', (3, 100, 800)),
    ]:
        assert parse(body, len(body), C.byref(p))
        assert (p.modo, p.limiar_permil, p.nivel_saida_permil) == expected
    invalid_forms = [b'', b'modo=0', b'limiar_permil=100',
        b'modo=4&limiar_permil=100', b'modo=-1&limiar_permil=100',
        b'modo=1&limiar_permil=0', b'modo=1&limiar_permil=1001',
        b'modo=0&modo=1&limiar_permil=10', b'modo=1&limiar_permil=1&x=1',
        b'modo=1&limiar_permil=10&', b'modo=1&limiar_permil=',
        b'modo=1&limiar_permil=4.2', b'modo=1&limiar_permil= 10',
        b'modo=1&limiar_permil=%31', b'modo=1&limiar_permil=4294967296',
        b'modo=1&limiar_permil=10\x00extra', b'x'*96,
        b'modo=2&limiar_permil=100&nivel_saida_permil=801',
        b'modo=2&limiar_permil=100&nivel_saida_permil=-1',
        b'modo=2&limiar_permil=100&nivel_saida_permil=4294967296',
        b'modo=2&limiar_permil=100&nivel_saida_permil=1&nivel_saida_permil=2']
    for body in invalid_forms:
        p = Params(0, 77, 321)
        assert not parse(body, len(body), C.byref(p)), body
        assert (p.modo, p.limiar_permil, p.nivel_saida_permil) == (0, 77, 321)
    print('PASS: parametros invalidos e formularios malformados nao alteram estado')

    # Leitores nao podem combinar os tres campos de publicacoes diferentes.
    a, b = Params(0, 7, 800), Params(2, 999, 53)
    assert put(C.byref(a))
    def writer():
        for i in range(15000):
            assert put(C.byref(a if i % 2 else b))
    def reader():
        read = Params()
        for _ in range(15000):
            get(C.byref(read))
            assert (read.modo, read.limiar_permil, read.nivel_saida_permil) in (
                (0, 7, 800), (2, 999, 53))
    with ThreadPoolExecutor(max_workers=3) as pool:
        for future in [pool.submit(writer), pool.submit(reader), pool.submit(reader)]:
            future.result()
    print('PASS: publicacao atomica coerente entre threads')

    state, flag, eq = Processor(), C.c_bool(), Equalizer()
    init(C.byref(state), C.byref(Params(0, 100)))
    eq_reset(C.byref(eq))
    rng = random.Random(20261104)
    for _ in range(20000):
        slot = rng.randint(-8388608, 8388607) * 256
        corrected = eq_process(C.byref(eq), slot, C.byref(flag))
        assert process(C.byref(state), corrected, C.byref(flag)) == corrected
        assert not flag.value
    print('PASS: bypass preserva bit a bit a saida da compensacao validada')

    for threshold in (1, 10, 100, 500, 1000):
        init(C.byref(state), C.byref(Params(1, threshold)))
        limit = 8388607 * threshold // 1000
        for sample in [-8388608, -limit-1, -limit, -1, 0, 1, limit, limit+1, 8388607]:
            if not -8388608 <= sample <= 8388607:
                continue
            value = process(C.byref(state), sample * 256, C.byref(flag))
            assert value == max(-limit, min(limit, sample)) * 256
            assert flag.value == (abs(sample) > limit)
    print('PASS: hard clipping simetrico exato, incluindo extremos PCM24')

    # Compara o C com a relacao racional ideal, sem repetir sua aritmetica Q20.
    for threshold in (1, 10, 100, 250, 500, 1000):
        limit = 8388607 * threshold // 1000
        for level in (0, 1, 230, 800):
            ceiling = 8388607 * level // 1000
            init(C.byref(state), C.byref(Params(2, threshold, level)))
            samples = [-8388608, -limit-1, -limit, -1, 0, 1, limit, limit+1,
                       8388607] + [rng.randint(-8388608, 8388607) for _ in range(100)]
            for sample in samples:
                if not -8388608 <= sample <= 8388607:
                    continue
                value = process(C.byref(state), sample * 256, C.byref(flag)) // 256
                ideal = max(-limit, min(limit, sample)) * ceiling / limit
                assert abs(value - ideal) <= 5, (threshold, level, sample, value, ideal)
                assert abs(value) <= ceiling
                assert flag.value == (abs(sample) > limit)
    # Corte a 25% e saida a 80%: ganho final de aproximadamente 3,2 vezes.
    init(C.byref(state), C.byref(Params(2, 250, 800)))
    assert abs(process(C.byref(state), 100000 * 256, C.byref(flag)) // 256 - 320000) <= 1
    assert not flag.value
    for sample in (1, 200000, 3000000, 8388607):
        pos = process(C.byref(state), sample * 256, C.byref(flag))
        neg = process(C.byref(state), -sample * 256, C.byref(flag))
        assert pos == -neg
    print('PASS: ganho reciproco, nivel, simetria e teto contra referencia matematica')

    init(C.byref(state), C.byref(Params(0, 100)))
    target = Params(1, 100)
    update(C.byref(state), C.byref(target))
    wave = [process(C.byref(state), 2000000 * 256, C.byref(flag)) for _ in range(240)]
    assert 838860 * 256 < wave[0] < 2000000 * 256
    assert wave[-1] == 838860 * 256
    assert all(a >= b for a, b in zip(wave, wave[1:]))
    target = Params(0, 100)
    update(C.byref(state), C.byref(target))
    wave = [process(C.byref(state), 2000000 * 256, C.byref(flag)) for _ in range(240)]
    assert wave[-1] == 2000000 * 256
    assert all(a <= b for a, b in zip(wave, wave[1:]))

    init(C.byref(state), C.byref(Params(1, 100)))
    target = Params(1, 50)
    values = []
    for i in range(480):
        if i % 48 == 0:
            update(C.byref(state), C.byref(target))
        values.append(process(C.byref(state), 2000000 * 256, C.byref(flag)))
    assert values[-1] == 419430 * 256
    assert all(a >= b for a, b in zip(values, values[1:]))
    print('PASS: rampas de modo e limiar completam sem saltos/reset por bloco')

    for origin, destination in ((0, 2), (1, 2), (2, 1), (2, 0)):
        init(C.byref(state), C.byref(Params(origin, 100)))
        before = process(C.byref(state), 2000000 * 256, C.byref(flag))
        update(C.byref(state), C.byref(Params(destination, 100)))
        wave = [process(C.byref(state), 2000000 * 256, C.byref(flag)) for _ in range(240)]
        if destination == 0:
            expected = 2000000
        elif destination == 1:
            expected = 838860
        else:
            expected = 6710885
        assert abs(wave[-1] // 256 - expected) <= 5
        assert max(abs(b - a) for a, b in zip([before] + wave, wave)) < 40000 * 256
        assert all(a <= b for a, b in zip(wave, wave[1:])) if wave[-1] > before else \
               all(a >= b for a, b in zip(wave, wave[1:]))
    init(C.byref(state), C.byref(Params(2, 100)))
    target = Params(2, 250, 230)
    for i in range(480):
        if i % 48 == 0:
            update(C.byref(state), C.byref(target))
        process(C.byref(state), 100000 * 256, C.byref(flag))
    assert state.ganho_atual_q20 == state.ganho_alvo_q20
    assert state.nivel_atual == state.nivel_alvo
    assert state.limite_atual == state.limite_alvo
    assert abs(process(C.byref(state), 100000 * 256, C.byref(flag)) // 256 - 92000) <= 1
    print('PASS: transicoes entre os tres modos e rampas de ganho/nivel em ate 10 ms')

    init(C.byref(state), C.byref(Params(1, 100)))
    for i in range(50000):
        if i % 48 == 0:
            update(C.byref(state), C.byref(Params(rng.randrange(2), rng.randint(1, 1000))))
        sample = rng.randint(-8388608, 8388607)
        out = process(C.byref(state), sample * 256, C.byref(flag))
        assert abs(out) <= abs(sample * 256)
        assert out % 256 == 0
    print('PASS: mudancas rapidas e escala completa sem overflow/ganho indesejado')

    # Ganho e corte podem ser retargetados antes de terminar a rampa anterior.
    for i in range(100000):
        if i % 13 == 0:
            update(C.byref(state), C.byref(Params(
                rng.randrange(3), rng.choice([1, 1000, rng.randint(1, 1000)]),
                rng.choice([0, 800, rng.randint(0, 800)]))))
        sample = rng.choice([-8388608, 8388607, rng.randint(-8388608, 8388607)])
        out = process(C.byref(state), sample * 256, C.byref(flag))
        assert abs(out) <= max(abs(sample * 256), 6710885 * 256)
        assert out % 256 == 0
    print('PASS: mudancas extremas nos tres modos sem overflow e com limites preservados')


if __name__ == '__main__':
    main()
