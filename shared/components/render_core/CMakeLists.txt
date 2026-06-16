idf_component_register(
    SRCS "render_core.c" "fonts_gen.c"
    INCLUDE_DIRS "include" "."
    REQUIRES epd_driver
)
