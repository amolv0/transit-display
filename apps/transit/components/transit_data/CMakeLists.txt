idf_component_register(
    SRCS "config.c" "gtfs.c" "board_build.c" "refresh.c"
    INCLUDE_DIRS "include"
    REQUIRES json render_core time_sync gtfs-rt nanopb
)
