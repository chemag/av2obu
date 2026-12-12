option(AV2OBU_SMALL_FOOTPRINT "small footprint build" OFF)

if(AV2OBU_SMALL_FOOTPRINT)
  message(STATUS "src: small footprint selected")
  add_compile_definitions(SMALL_FOOTPRINT)
else()
  message(STATUS "src: normal footprint selected")
  add_compile_definitions(FDUMP_DEFINE)
  add_compile_definitions(FPRINT_ERRORS)
endif()

add_library(av2obu
    rtc_common.cc
    av2_common.cc
    av2_utils.cc
    av2_obu_header_parser.cc
    av2_timing_info_parser.cc
    av2_seg_info_parser.cc
    av2_tile_info_parser.cc
    av2_sequence_header_parser.cc
    av2_multi_frame_header_parser.cc
    av2_multistream_decoder_operation_parser.cc
    av2_layer_config_record_parser.cc
    av2_atlas_segment_info_parser.cc
    av2_operating_point_set_parser.cc
    av2_buffer_removal_timing_parser.cc
    av2_quantizer_matrix_parser.cc
    av2_film_grain_parser.cc
    av2_content_interpretation_parser.cc
    av2_metadata_parser.cc
    av2_quantization_params_parser.cc
    av2_segmentation_params_parser.cc
    av2_filter_params_parser.cc
    av2_lr_params_parser.cc
    av2_ccso_params_parser.cc
    av2_global_motion_params_parser.cc
    av2_frame_header_parser.cc
    av2_tile_group_parser.cc
    av2_obu_parser.cc
    av2_ivf_parser.cc
    av2_bitstream_parser.cc
    av2_configuration_box_parser.cc
)

target_include_directories(av2obu PUBLIC ../include/)

# https://cmake.org/cmake/help/latest/guide/tutorial/index.html#adding-a-version-number-and-configured-header-file
configure_file(config.h.in config.h)

# this allows the 'config.h' file to be used throughout the program
target_include_directories(av2obu PUBLIC "${CMAKE_CURRENT_BINARY_DIR}")
