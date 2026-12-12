find_package(GTest REQUIRED)

include_directories(PUBLIC ../src)

# MacOS requirements
include_directories(PUBLIC /usr/local/include)
link_directories(/usr/local/lib)

add_compile_definitions(FDUMP_DEFINE)

function(add_av2obu_test TARGET)
  add_executable(${TARGET} ${TARGET}.cc)
  add_test(${TARGET} ${TARGET})
  target_link_libraries(${TARGET} PUBLIC av2obu)
  target_link_libraries(${TARGET} PUBLIC GTest::gtest GTest::gtest_main)
endfunction()

add_av2obu_test(av2_common_unittest)
add_av2obu_test(av2_obu_header_parser_unittest)
add_av2obu_test(av2_timing_info_parser_unittest)
add_av2obu_test(av2_seg_info_parser_unittest)
add_av2obu_test(av2_tile_info_parser_unittest)
add_av2obu_test(av2_sequence_header_parser_unittest)
add_av2obu_test(av2_multi_frame_header_parser_unittest)
add_av2obu_test(av2_multistream_decoder_operation_parser_unittest)
add_av2obu_test(av2_layer_config_record_parser_unittest)
add_av2obu_test(av2_atlas_segment_info_parser_unittest)
add_av2obu_test(av2_operating_point_set_parser_unittest)
add_av2obu_test(av2_buffer_removal_timing_parser_unittest)
add_av2obu_test(av2_quantizer_matrix_parser_unittest)
add_av2obu_test(av2_film_grain_parser_unittest)
add_av2obu_test(av2_content_interpretation_parser_unittest)
add_av2obu_test(av2_metadata_parser_unittest)
add_av2obu_test(av2_quantization_params_parser_unittest)
