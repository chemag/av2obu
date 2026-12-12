/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 *
 * An AV2 OBU Parser. It accepts 2x input formats:
 * (1) IVF files (detected by the "DKIF" signature, or forced with --ivf).
 * (2) Length delimited bitstream format files (Annex B of the AV2 spec,
 *   e.g. the output of "avmenc --obu", or an MP4 sample), forced with
 *   --obu.
 * It dumps the contents of each OBU read.
 */

#if defined WIN32 || defined _WIN32 || defined __CYGWIN__
#include "ya_getopt.h"
#else
#include <getopt.h>
#endif
#include <stdio.h>
#include <stdlib.h>

#include <cinttypes>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "av2_bitstream_parser.h"
#include "av2_bitstream_parser_state.h"
#include "av2_common.h"
#include "av2_configuration_box_parser.h"
#include "av2_ivf_parser.h"
#include "av2_obu_parser.h"
#include "av2_utils.h"
#include "config.h"

extern int optind;

// exit codes: tell a bitstream we do not support from a broken one
constexpr int kExitOk = 0;
constexpr int kExitInvalidBitstream = 1;
constexpr int kExitUnimplemented = 2;

enum Dumpmode { dump_all, dump_length, dump_reads };
enum Inputformat { input_auto, input_ivf, input_obu };

typedef struct arg_options {
  int debug;
  Dumpmode dumpmode;
  Inputformat inputformat;
  bool as_one_line;
  bool add_offset;
  bool add_length;
  bool add_parsed_length;
  char* av2c_file;
  char* infile;
  char* outfile;
} arg_options;

// default option values
arg_options DEFAULT_OPTIONS{
    .debug = 0,
    .dumpmode = dump_all,
    .inputformat = input_auto,
    .as_one_line = true,
    .add_offset = false,
    .add_length = false,
    .add_parsed_length = false,
    .av2c_file = nullptr,
    .infile = nullptr,
    .outfile = nullptr,
};

void usage(char* name) {
  fprintf(stderr, "usage: %s [options] [<infile>]\n", name);
  fprintf(stderr, "where options are:\n");
  fprintf(stderr, "\t-d:\t\tIncrease debug verbosity [default: %i]\n",
          DEFAULT_OPTIONS.debug);
  fprintf(stderr, "\t-q:\t\tZero debug verbosity\n");
  fprintf(stderr, "\t-i <infile>:\t\tAV2 file to parse [default: stdin]\n");
  fprintf(stderr, "\t-o <output>:\t\tAV2 parsing output [default: stdout]\n");
  fprintf(stderr,
          "\t--av2c-file <infile>:\t\tav2C payload (no box header) to parse "
          "bitstream state from [default: none]\n");
  fprintf(stderr, "\t--ivf:\t\tInput is an IVF file\n");
  fprintf(stderr,
          "\t--obu:\t\tInput is a length delimited bitstream format (OBU) "
          "file\n");
  fprintf(stderr,
          "\t--auto:\t\tDetect the input format (IVF if it starts with "
          "\"DKIF\", OBU otherwise) [default]\n");
  fprintf(stderr, "\t--dump-all\t\tDump all the parsed contents [default]\n");
  fprintf(stderr, "\t--dump-length\t\tDump one CSV line per OBU\n");
  fprintf(stderr,
          "\t--dump-reads\t\tDump one CSV line per syntax element read "
          "(frame number, bit offset in the frame, number of bits, value, "
          "and descriptor)\n");
  fprintf(stderr, "\t--as-one-line:\tSet as_one_line flag%s\n",
          DEFAULT_OPTIONS.as_one_line ? " [default]" : "");
  fprintf(stderr, "\t--no-as-one-line:\tReset as_one_line flag%s\n",
          !DEFAULT_OPTIONS.as_one_line ? " [default]" : "");
  fprintf(stderr, "\t--add-offset:\tSet add_offset flag%s\n",
          DEFAULT_OPTIONS.add_offset ? " [default]" : "");
  fprintf(stderr, "\t--no-add-offset:\tReset add_offset flag%s\n",
          !DEFAULT_OPTIONS.add_offset ? " [default]" : "");
  fprintf(stderr, "\t--add-length:\tSet add_length flag%s\n",
          DEFAULT_OPTIONS.add_length ? " [default]" : "");
  fprintf(stderr, "\t--no-add-length:\tReset add_length flag%s\n",
          !DEFAULT_OPTIONS.add_length ? " [default]" : "");
  fprintf(stderr, "\t--add-parsed-length:\tSet add_parsed_length flag%s\n",
          DEFAULT_OPTIONS.add_parsed_length ? " [default]" : "");
  fprintf(stderr, "\t--no-add-parsed-length:\tReset add_parsed_length flag%s\n",
          !DEFAULT_OPTIONS.add_parsed_length ? " [default]" : "");
  fprintf(stderr, "\t--version:\t\tDump version number\n");
  fprintf(stderr, "\t-h:\t\tHelp\n");
  exit(-1);
}

// long options with no equivalent short option
enum {
  QUIET_OPTION = CHAR_MAX + 1,
  IVF_OPTION,
  OBU_OPTION,
  AUTO_OPTION,
  DUMP_ALL_OPTION,
  DUMP_LENGTH_OPTION,
  DUMP_READS_OPTION,
  AS_ONE_LINE_FLAG_OPTION,
  NO_AS_ONE_LINE_FLAG_OPTION,
  ADD_OFFSET_FLAG_OPTION,
  NO_ADD_OFFSET_FLAG_OPTION,
  ADD_LENGTH_FLAG_OPTION,
  NO_ADD_LENGTH_FLAG_OPTION,
  ADD_PARSED_LENGTH_FLAG_OPTION,
  NO_ADD_PARSED_LENGTH_FLAG_OPTION,
  AV2C_FILE_OPTION,
  VERSION_OPTION,
  HELP_OPTION
};

int parse_args(int argc, char** argv, arg_options* options) {
  int c;

  // set default options
  *options = DEFAULT_OPTIONS;

  // getopt_long stores the option index here
  int optindex = 0;

  // long options
  static struct option longopts[] = {
      // matching options to short options
      {"debug", no_argument, NULL, 'd'},
      {"infile", required_argument, NULL, 'i'},
      {"outfile", required_argument, NULL, 'o'},
      // options without a short option
      {"quiet", no_argument, NULL, QUIET_OPTION},
      {"ivf", no_argument, NULL, IVF_OPTION},
      {"obu", no_argument, NULL, OBU_OPTION},
      {"auto", no_argument, NULL, AUTO_OPTION},
      {"dump-all", no_argument, NULL, DUMP_ALL_OPTION},
      {"dump-length", no_argument, NULL, DUMP_LENGTH_OPTION},
      {"dump-reads", no_argument, NULL, DUMP_READS_OPTION},
      {"as-one-line", no_argument, NULL, AS_ONE_LINE_FLAG_OPTION},
      {"no-as-one-line", no_argument, NULL, NO_AS_ONE_LINE_FLAG_OPTION},
      {"add-offset", no_argument, NULL, ADD_OFFSET_FLAG_OPTION},
      {"no-add-offset", no_argument, NULL, NO_ADD_OFFSET_FLAG_OPTION},
      {"add-length", no_argument, NULL, ADD_LENGTH_FLAG_OPTION},
      {"no-add-length", no_argument, NULL, NO_ADD_LENGTH_FLAG_OPTION},
      {"add-parsed-length", no_argument, NULL, ADD_PARSED_LENGTH_FLAG_OPTION},
      {"no-add-parsed-length", no_argument, NULL,
       NO_ADD_PARSED_LENGTH_FLAG_OPTION},
      {"av2c-file", required_argument, NULL, AV2C_FILE_OPTION},
      {"version", no_argument, NULL, VERSION_OPTION},
      {"help", no_argument, NULL, HELP_OPTION},
      {NULL, 0, NULL, 0}};

  // parse arguments
  while ((c = getopt_long(argc, argv, "dqi:o:h", longopts, &optindex)) != -1) {
    switch (c) {
      case 'd':
        options->debug += 1;
        break;
      case 'q':
      case QUIET_OPTION:
        options->debug = 0;
        break;
      case 'i':
        options->infile = optarg;
        break;
      case 'o':
        options->outfile = optarg;
        break;
      case IVF_OPTION:
        options->inputformat = input_ivf;
        break;
      case OBU_OPTION:
        options->inputformat = input_obu;
        break;
      case AUTO_OPTION:
        options->inputformat = input_auto;
        break;
      case DUMP_ALL_OPTION:
        options->dumpmode = dump_all;
        break;
      case DUMP_LENGTH_OPTION:
        options->dumpmode = dump_length;
        break;
      case DUMP_READS_OPTION:
        options->dumpmode = dump_reads;
        break;
      case AS_ONE_LINE_FLAG_OPTION:
        options->as_one_line = true;
        break;
      case NO_AS_ONE_LINE_FLAG_OPTION:
        options->as_one_line = false;
        break;
      case ADD_OFFSET_FLAG_OPTION:
        options->add_offset = true;
        break;
      case NO_ADD_OFFSET_FLAG_OPTION:
        options->add_offset = false;
        break;
      case ADD_LENGTH_FLAG_OPTION:
        options->add_length = true;
        break;
      case NO_ADD_LENGTH_FLAG_OPTION:
        options->add_length = false;
        break;
      case ADD_PARSED_LENGTH_FLAG_OPTION:
        options->add_parsed_length = true;
        break;
      case NO_ADD_PARSED_LENGTH_FLAG_OPTION:
        options->add_parsed_length = false;
        break;
      case AV2C_FILE_OPTION:
        options->av2c_file = optarg;
        break;
      case VERSION_OPTION:
        fprintf(stdout, "version: %s\n", PROJECT_VERSION);
        exit(0);
      case 'h':
      case HELP_OPTION:
      default:
        usage(argv[0]);
    }
  }

  // a trailing argument is the input file
  if (optind < argc) {
    if (options->infile != nullptr || optind + 1 < argc) {
      fprintf(stderr, "error: too many input files\n");
      return -1;
    }
    options->infile = argv[optind];
  }

  return 0;
}

namespace {
// one syntax element read (see av2obu::SetReadTraceCallback())
struct ReadEvent {
  size_t bit_offset;  // in the input file buffer
  size_t num_bits;
  int64_t value;
  const char* kind;
};

struct ReadTrace {
  const uint8_t* data;
  size_t length;
  std::vector<ReadEvent> events;
};

void RecordRead(void* ctx, const uint8_t* buffer, size_t start_bit,
                size_t num_bits, int64_t value, const char* kind) {
  auto* trace = static_cast<ReadTrace*>(ctx);
  // reads from other buffers (e.g. the av2C file) are not recorded
  if (buffer < trace->data || buffer >= trace->data + trace->length) {
    return;
  }
  size_t bit_offset = 8 * static_cast<size_t>(buffer - trace->data) + start_bit;
  trace->events.push_back({bit_offset, num_bits, value, kind});
}
}  // namespace

#ifdef FDUMP_DEFINE
namespace {
// dump one OBU as a CSV line
void dump_obu_csv(FILE* outfp, int obu_num, int frame_num,
                  const av2obu::Av2ObuParser::ObuState& obu) {
  uint32_t obu_type = obu.obu_header->obu_type;
  std::string frame_type = "";
  std::string show_existing_frame = "";
  std::string immediate_output_frame = "";
  std::string implicit_output_frame = "";
  std::string order_hint = "";
  std::string frame_width = "";
  std::string frame_height = "";
  std::string refresh_frame_flags = "";
  // the frame header carried by this OBU (if any)
  const av2obu::Av2FrameHeaderParser::FrameHeaderState* frame_header =
      obu.frame_header.get();
  if (frame_header == nullptr && obu.tile_group != nullptr) {
    frame_header = obu.tile_group->frame_header.get();
  }
  if (frame_header != nullptr) {
    frame_type = av2obu::FrameTypeToString(frame_header->FrameType);
    show_existing_frame = std::to_string(frame_header->ShowExistingFrame);
    immediate_output_frame =
        std::to_string(frame_header->immediate_output_frame);
    implicit_output_frame = std::to_string(frame_header->implicit_output_frame);
    order_hint = std::to_string(frame_header->OrderHint);
    if (!frame_header->ShowExistingFrame) {
      frame_width = std::to_string(frame_header->FrameWidth);
      frame_height = std::to_string(frame_header->FrameHeight);
    }
    refresh_frame_flags = std::to_string(frame_header->refresh_frame_flags);
  }
  fprintf(outfp, "%i,%i,%zu,%" PRIu32 ",%s,%zu,%s,%s,%s,%s,%s,%s,%s,%s\n",
          obu_num, frame_num, obu.offset, obu_type,
          av2obu::ObuTypeToString(obu_type).c_str(), obu.length,
          frame_type.c_str(), show_existing_frame.c_str(),
          immediate_output_frame.c_str(), implicit_output_frame.c_str(),
          order_hint.c_str(), frame_width.c_str(), frame_height.c_str(),
          refresh_frame_flags.c_str());
}
}  // namespace
#endif  // FDUMP_DEFINE

int main(int argc, char** argv) {
  arg_options options;

  // parse args
  if (parse_args(argc, argv, &options) != 0) {
    usage(argv[0]);
    exit(-1);
  }

  // print args
  if (options.debug > 1) {
    printf("options.debug = %i\n", options.debug);
    printf("options.infile = %s\n",
           (options.infile == nullptr) ? "null" : options.infile);
    printf("options.outfile = %s\n",
           (options.outfile == nullptr) ? "null" : options.outfile);
  }

  // 1. prepare bitstream parsing
  av2obu::ParsingOptions parsing_options;
  parsing_options.add_offset = options.add_offset;
  parsing_options.add_length = options.add_length;
  parsing_options.add_parsed_length = options.add_parsed_length;

  av2obu::reset_unimplemented_count();
  av2obu::Av2BitstreamParserState bitstream_parser_state;

  // 2. parse the av2C (if any): its sequence header goes into the
  // bitstream parser state
  std::unique_ptr<av2obu::Av2ConfigurationBoxParser::ConfigurationBoxState>
      configuration_box;
  if (options.av2c_file != nullptr) {
    std::vector<uint8_t> av2c_buffer;
    if (av2obu::Av2Utils::ReadFile(options.av2c_file, av2c_buffer) < 0) {
      return -1;
    }
    configuration_box =
        av2obu::Av2ConfigurationBoxParser::ParseConfigurationBox(
            av2c_buffer.data(), av2c_buffer.size(), &bitstream_parser_state,
            parsing_options);
    if (configuration_box == nullptr) {
      fprintf(stderr, "error: cannot parse av2C file\n");
      return kExitInvalidBitstream;
    }
  }

  // 3. read infile into buffer
  std::vector<uint8_t> buffer;
  if (av2obu::Av2Utils::ReadFile(options.infile, buffer) < 0) {
    return -1;
  }

  // 4. parse buffer
  ReadTrace read_trace;
  read_trace.data = buffer.data();
  read_trace.length = buffer.size();
  if (options.dumpmode == dump_reads) {
    av2obu::SetReadTraceCallback(RecordRead, &read_trace);
  }
  bool is_ivf = (options.inputformat == input_ivf) ||
                (options.inputformat == input_auto &&
                 av2obu::Av2IvfParser::IsIvf(buffer.data(), buffer.size()));
  std::unique_ptr<av2obu::Av2BitstreamParser::IvfBitstreamState> ivf_bitstream;
  // the list of temporal units (one per IVF frame, or a single one)
  std::vector<const av2obu::Av2BitstreamParser::BitstreamState*> bitstreams;
  std::unique_ptr<av2obu::Av2BitstreamParser::BitstreamState> bitstream;
  if (is_ivf) {
    ivf_bitstream = av2obu::Av2BitstreamParser::ParseIvfBitstream(
        buffer.data(), buffer.size(), &bitstream_parser_state, parsing_options);
    if (ivf_bitstream == nullptr) {
      fprintf(stderr, "error: cannot parse IVF file\n");
      return kExitInvalidBitstream;
    }
    for (const auto& frame : ivf_bitstream->frames) {
      bitstreams.push_back(frame.get());
    }
  } else {
    bitstream = av2obu::Av2BitstreamParser::ParseBitstream(
        buffer.data(), buffer.size(), &bitstream_parser_state, parsing_options);
    bitstreams.push_back(bitstream.get());
  }
  av2obu::SetReadTraceCallback(nullptr, nullptr);

#ifdef FDUMP_DEFINE
  // 5. dump parsed output

  // 5.1. get outfile file descriptor
  FILE* outfp;
  bool must_close_fp = false;
  if (options.outfile == nullptr ||
      (strlen(options.outfile) == 1 && options.outfile[0] == '-')) {
    // use stdout
    outfp = stdout;
  } else {
    must_close_fp = true;
    outfp = fopen(options.outfile, "wb");
    if (outfp == nullptr) {
      // did not work
      fprintf(stderr, "Could not open output file: \"%s\"\n", options.outfile);
      return -1;
    }
  }

  int indent_level = (options.as_one_line) ? -1 : 0;
  if (configuration_box != nullptr && options.dumpmode == dump_all) {
    configuration_box->fdump(outfp, indent_level, parsing_options);
    fprintf(outfp, "\n");
  }
  if (options.dumpmode == dump_reads) {
    // one CSV line per read: the frame (IVF frame, or 0 for the whole OBU
    // file), and the bit offset in the frame
    fprintf(outfp, "frame_num,bit_offset,num_bits,value,kind\n");
    size_t frame_index = 0;
    for (const auto& event : read_trace.events) {
      size_t frame_offset = 0;
      if (ivf_bitstream != nullptr) {
        const auto& frames = ivf_bitstream->ivf->frames;
        size_t byte_offset = event.bit_offset / 8;
        // the events come in file order
        while (frame_index + 1 < frames.size() &&
               byte_offset >= frames[frame_index + 1].offset) {
          frame_index++;
        }
        frame_offset = frames[frame_index].offset;
      }
      fprintf(outfp, "%zu,%zu,%zu,%" PRId64 ",%s\n", frame_index,
              event.bit_offset - 8 * frame_offset, event.num_bits, event.value,
              event.kind);
    }
  } else if (options.dumpmode == dump_length) {
    // add a CSV header
    fprintf(outfp,
            "obu_num,frame_num,offset,obu_type,obu_type_str,obu_length_bytes,"
            "frame_type,show_existing_frame,immediate_output_frame,"
            "implicit_output_frame,order_hint,frame_width,frame_height,"
            "refresh_frame_flags\n");
  } else if (ivf_bitstream != nullptr) {
    ivf_bitstream->ivf->fdump(outfp, indent_level);
    fprintf(outfp, "\n");
  }

  // 5.2. dump the contents of each OBU
  int obu_num = 0;
  int frame_num = 0;
  for (const auto* tu : bitstreams) {
    if (options.dumpmode == dump_reads) {
      break;
    }
    if (options.dumpmode == dump_all && ivf_bitstream != nullptr) {
      const auto& frame =
          ivf_bitstream->ivf->frames[static_cast<size_t>(frame_num)];
      fprintf(outfp,
              "frame { frame_num: %i pts: %" PRIu64 " size: %" PRIu32 " }\n",
              frame_num, frame.pts, frame.frame_size);
    }
    for (const auto& obu : tu->obus) {
      if (options.dumpmode == dump_all) {
        obu->fdump(outfp, indent_level, parsing_options);
        fprintf(outfp, "\n");
      } else {
        dump_obu_csv(outfp, obu_num, frame_num, *obu);
      }
      obu_num += 1;
    }
    frame_num += 1;
  }

  // clean-up FD
  if (must_close_fp) {
    fclose(outfp);
  }
#endif  // FDUMP_DEFINE

  // 6. report how the parse went
  //   kExitOk: every OBU parsed
  //   kExitInvalidBitstream: at least one OBU did not parse
  //   kExitUnimplemented: the bitstream needs syntax we do not support yet
  size_t unparsed_obus = 0;
  size_t unparsed_bytes = 0;
  for (const auto* tu : bitstreams) {
    unparsed_bytes += tu->unparsed_length;
    for (const auto& obu : tu->obus) {
      if (!obu->payload_parsed) {
        unparsed_obus += 1;
      }
    }
  }
  uint32_t unimplemented = av2obu::get_unimplemented_count();
  if (unimplemented > 0) {
    fprintf(stderr,
            "error: bitstream uses %" PRIu32
            " unimplemented syntax structure(s)\n",
            unimplemented);
    return kExitUnimplemented;
  }
  if (unparsed_obus > 0 || unparsed_bytes > 0) {
    fprintf(stderr, "error: %zu OBU(s) left unparsed, %zu trailing bytes\n",
            unparsed_obus, unparsed_bytes);
    return kExitInvalidBitstream;
  }
  return kExitOk;
}
