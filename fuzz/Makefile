# Regenerate the fuzzers (and their seed corpus) from the unit tests.
#
# Each fuzzer is produced by converter.py out of the code between the
# "fuzzer::conv: begin" and "fuzzer::conv: end" markers in the matching
# unit test, and its seed corpus out of the "fuzzer::conv: data" buffers.

FUZZERS = \
    av2_obu_header_parser_fuzzer.cc \
    av2_timing_info_parser_fuzzer.cc \
    av2_seg_info_parser_fuzzer.cc \
    av2_tile_info_parser_fuzzer.cc \
    av2_sequence_header_parser_fuzzer.cc \
    av2_multi_frame_header_parser_fuzzer.cc \
    av2_multistream_decoder_operation_parser_fuzzer.cc \
    av2_layer_config_record_parser_fuzzer.cc \
    av2_atlas_segment_info_parser_fuzzer.cc \
    av2_operating_point_set_parser_fuzzer.cc \
    av2_buffer_removal_timing_parser_fuzzer.cc \
    av2_quantizer_matrix_parser_fuzzer.cc \
    av2_film_grain_parser_fuzzer.cc \
    av2_content_interpretation_parser_fuzzer.cc \
    av2_metadata_parser_fuzzer.cc \
    av2_quantization_params_parser_fuzzer.cc \
    av2_segmentation_params_parser_fuzzer.cc \
    av2_filter_params_parser_fuzzer.cc \
    av2_lr_params_parser_fuzzer.cc \
    av2_ccso_params_parser_fuzzer.cc \
    av2_global_motion_params_parser_fuzzer.cc \
    av2_frame_header_parser_fuzzer.cc \
    av2_tile_group_parser_fuzzer.cc \
    av2_obu_parser_fuzzer.cc \
    av2_ivf_parser_fuzzer.cc \
    av2_bitstream_parser_fuzzer.cc \
    av2_configuration_box_parser_fuzzer.cc


all: $(FUZZERS)

av2_%_fuzzer.cc: ../test/av2_%_unittest.cc converter.py
	./converter.py $< ./

clean:
	\rm -rf $(FUZZERS) corpus/
