cmake_minimum_required(VERSION 3.16)

# Pull in the shared components used across the transit and stock displays.
set(EXTRA_COMPONENT_DIRS "../../shared/components")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(transit_display)

# GTFS FeedEntity exceeds 64kB (stop_time_update[256]); nanopb needs 32-bit fields.
# Must be set for every component that includes pb.h / the generated headers.
idf_build_set_property(COMPILE_DEFINITIONS "PB_FIELD_32BIT" APPEND)
