# Pedal DSP

Pedal digital de distorção para guitarra com ESP32. O áudio é mono, processado a 48 kHz. Os ajustes são feitos no navegador, pela rede Wi-Fi do pedal.

- [Firmware R11, instalação e testes](pedal_dsp/)
- [PCB V3, esquemático e projeto no Proteus](hardware/eletronica/)
- [Carcaça V12, STLs e desenhos técnicos](hardware/mecanica/)
- [Manual de uso](pedal_dsp/docs/guia_uso/Manual_Pedal_DSP.pdf)
- [Prévia da interface](pedal_dsp/previews/LEIA-ME.md)

## Compilar

Com o ambiente do ESP-IDF 6.0.2 ativo:

~~~powershell
cd pedal_dsp
idf.py build
~~~

Projeto acadêmico de Gabriel Albano e Lucas Eduardo Mebs.
