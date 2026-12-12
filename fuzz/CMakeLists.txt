include_directories(PUBLIC ../include)

include_directories(PUBLIC ../src)

# MacOS requirements
include_directories(PUBLIC /usr/local/include)
link_directories(/usr/local/lib)

add_compile_definitions(FDUMP_DEFINE)

# the top level CMakeLists.txt instruments everything, including the
# library, with -fsanitize=address,undefined -fsanitize=fuzzer-no-link.
# Only the libFuzzer entry point is added here, where the targets are.
add_link_options(-fsanitize=fuzzer)

function(add_fuzzer TARGET)
  if(NOT WIN32)
    add_executable(${TARGET} ${TARGET}.cc)
    target_link_libraries(${TARGET} PUBLIC av2obu)
  endif()
endfunction()

add_fuzzer(av2_obu_header_parser_fuzzer)
add_fuzzer(av2_timing_info_parser_fuzzer)
add_fuzzer(av2_seg_info_parser_fuzzer)
add_fuzzer(av2_tile_info_parser_fuzzer)
add_fuzzer(av2_sequence_header_parser_fuzzer)
add_fuzzer(av2_multi_frame_header_parser_fuzzer)
add_fuzzer(av2_multistream_decoder_operation_parser_fuzzer)
add_fuzzer(av2_layer_config_record_parser_fuzzer)
add_fuzzer(av2_atlas_segment_info_parser_fuzzer)
add_fuzzer(av2_operating_point_set_parser_fuzzer)
add_fuzzer(av2_buffer_removal_timing_parser_fuzzer)
add_fuzzer(av2_quantizer_matrix_parser_fuzzer)
add_fuzzer(av2_film_grain_parser_fuzzer)
add_fuzzer(av2_content_interpretation_parser_fuzzer)
add_fuzzer(av2_metadata_parser_fuzzer)
add_fuzzer(av2_quantization_params_parser_fuzzer)
add_fuzzer(av2_segmentation_params_parser_fuzzer)
add_fuzzer(av2_filter_params_parser_fuzzer)
add_fuzzer(av2_lr_params_parser_fuzzer)
add_fuzzer(av2_ccso_params_parser_fuzzer)
add_fuzzer(av2_global_motion_params_parser_fuzzer)
add_fuzzer(av2_frame_header_parser_fuzzer)
add_fuzzer(av2_tile_group_parser_fuzzer)
add_fuzzer(av2_obu_parser_fuzzer)
add_fuzzer(av2_ivf_parser_fuzzer)
add_fuzzer(av2_bitstream_parser_fuzzer)
add_fuzzer(av2_configuration_box_parser_fuzzer)
