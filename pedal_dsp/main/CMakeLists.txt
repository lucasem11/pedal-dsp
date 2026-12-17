idf_component_register(
    SRCS
        "app_main.c"
        "audio_control.c"
        "control_protocol.c"
        "audio_processor.c"
        "distortion_models.c"
        "dsp_filters.c"
        "custom_effect.c"
        "custom_control.c"
        "settings_codec.c"
        "settings_store.c"
        "effect_engine.c"
        "audio_input.c"
        "input_monitor.c"
        "audio_engine.c"
        "diagnostics.c"
        "web_interface.c"
    PRIV_REQUIRES
        esp_driver_gpio
        esp_driver_i2s
        esp_timer
        esp_wifi
        esp_event
        esp_netif
        esp_http_server
        nvs_flash
    INCLUDE_DIRS "."
    EMBED_TXTFILES "web/index.html" "web/eq_response.js" "web/mobile_sliders.js"
        "web/skin.css" "web/skin_carbon.css" "web/skin_silver.css"
)

# Apenas o novo DSP: reduzir custo de FIR/curvas/filtros sem fast-math.
# Preserva a compilacao das fontes legadas e a configuracao global do projeto.
set_source_files_properties(custom_effect.c dsp_filters.c effect_engine.c
    PROPERTIES COMPILE_OPTIONS "-O2")
