# SPDX-License-Identifier: MIT
# Focused correction for the pinned LVGL revision. Never edit a shared cache.
set(_cp0_neon "${lvgl_SOURCE_DIR}/src/draw/sw/blend/neon/lv_draw_sw_blend_neon_to_rgb888.c")
file(SHA256 "${_cp0_neon}" _cp0_neon_hash)
if(NOT _cp0_neon_hash STREQUAL "2474db675a391795172ae856a3649062f894c9f72dfb3428d3732c8baec74c6d")
    message(FATAL_ERROR "Review the LVGL NEON alpha correction against the selected source revision")
endif()
file(READ "${_cp0_neon}" _cp0_neon_source)
# A signed 0xFF << 24 overflows int. Keep the identical alpha bits unsigned.
string(REPLACE "(0xFF << 24)" "(0xFFu << 24)" _cp0_neon_fixed "${_cp0_neon_source}")
set(_cp0_neon_copy "${CMAKE_CURRENT_BINARY_DIR}/generated/lvgl-neon-alpha.c")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(CONFIGURE OUTPUT "${_cp0_neon_copy}" CONTENT "${_cp0_neon_fixed}" @ONLY)
set_source_files_properties("${_cp0_neon}" TARGET_DIRECTORY lvgl PROPERTIES HEADER_FILE_ONLY TRUE)
target_sources(lvgl PRIVATE "${_cp0_neon_copy}")
get_filename_component(_cp0_neon_directory "${_cp0_neon}" DIRECTORY)
set_source_files_properties("${_cp0_neon_copy}" TARGET_DIRECTORY lvgl PROPERTIES INCLUDE_DIRECTORIES "${_cp0_neon_directory}")
