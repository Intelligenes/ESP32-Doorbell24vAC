idf_component_register(
    SRCS "main.c" "audio.c" "press_detector.c" "chime_synth.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES driver esp_timer
)
