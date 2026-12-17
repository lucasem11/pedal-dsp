$ErrorActionPreference = 'Stop'
$taskProject = Split-Path -Parent $PSScriptRoot
$taskCompiler = Get-Command gcc -ErrorAction SilentlyContinue
if ($taskCompiler) { $taskGcc = $taskCompiler.Source }
else { $taskGcc = 'C:\Program Files\GNU Octave\Octave-11.1.0\mingw64\bin\gcc.exe' }
if (-not (Test-Path -LiteralPath $taskGcc)) { throw 'Coloque um GCC Windows de 64 bits no PATH.' }
$env:PATH = (Split-Path -Parent $taskGcc) + ';' + $env:PATH
Push-Location -LiteralPath $taskProject
try {
    New-Item -ItemType Directory -Path build -Force | Out-Null
    $taskOptions = @('-std=c11','-O2','-Wall','-Wextra','-Werror','-ftrapv','-shared','-static-libgcc','-Wl,--export-all-symbols')
    $taskReference = @('adc_compensation','audio_control','audio_processor','distortion_models','control_protocol') | ForEach-Object { 'tests/referencias/r5/main/' + $_ + '.c' }
    & $taskGcc @taskOptions @taskReference -o build/audio_host_r5ref.dll
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar referencia R5.' }
    $taskSources = @('adc_compensation','audio_control','audio_processor','distortion_models','control_protocol','dsp_filters','custom_effect','custom_control','effect_engine') | ForEach-Object { 'main/' + $_ + '.c' }
    $taskR6Sources = $taskSources | ForEach-Object { 'tests/referencias/r6/' + $_ }
    & $taskGcc @taskOptions '-Itests/referencias/r6/main' @taskR6Sources tests/referencias/r6/tests/custom_host_helpers.c '-lm' -o build/audio_host_r6ref.dll
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar referencia R6.' }
    # Compensacao antiga permanece SOMENTE no host para regressao historica.
    # O build ESP32 inclui audio_input.c, sem adc_compensation.c.
    & $taskGcc @taskOptions '-Imain' '-Itests/nvs_stub' @taskSources main/audio_input.c main/input_monitor.c main/settings_codec.c main/settings_store.c tests/nvs_stub/nvs_fake.c tests/custom_host_helpers.c '-lm' -o build/audio_host_r10.dll
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar DSP/ajustes R10 para host.' }
    python tests/test_input_monitor.py build/audio_host_r10.dll
    if ($LASTEXITCODE -ne 0) { throw 'Falha no aviso de entrada alta.' }
    python tests/test_audio_input.py build/audio_host_r10.dll
    if ($LASTEXITCODE -ne 0) { throw 'Falha na entrada ADC sem compensacao.' }
    python tests/test_audio_control.py build/audio_host_r10.dll
    if ($LASTEXITCODE -ne 0) { throw 'Falha no controle/legado.' }
    python tests/test_adc_compensation.py build/audio_host_r10.dll
    if ($LASTEXITCODE -ne 0) { throw 'Falha na compensacao.' }
    python tests/test_custom_effect.py build/audio_host_r10.dll build/audio_host_r5ref.dll build/audio_host_r6ref.dll
    if ($LASTEXITCODE -ne 0) { throw 'Falha no motor personalizado/regressao R5.' }
    python tests/test_settings.py build/audio_host_r10.dll
    if ($LASTEXITCODE -ne 0) { throw 'Falha na retencao dos ajustes.' }
    python tests/test_eq_graph.py build/audio_host_r10.dll
    if ($LASTEXITCODE -ne 0) { throw 'Falha nas curvas de EQ.' }
    node tests/test_web_ui.cjs
    if ($LASTEXITCODE -ne 0) { throw 'Falha na pagina web.' }
}
finally { Pop-Location }
