# Small AV2 test streams (IVF and length delimited OBU format).
#
# All the streams are up to 10 frames of (at most) 176x144 testsrc, encoded
# with the AVM reference encoder (avmenc). They are kept tiny on purpose:
# their bytes feed the unit tests and the fuzzing corpus.
#
# Each stream has a syntax element trace (.avmtrace) written by an
# instrumented AVM decoder (see avm_rb_trace.patch and the avmdec-trace
# target), which check_trace.py compares with the av2obu reads.

SRC = -f lavfi -i testsrc=size=176x144:rate=30 -frames:v 10
Y4M = ffmpeg -loglevel error -y $(SRC) -pix_fmt yuv420p -f yuv4mpegpipe -
Y4M_10 = ffmpeg -loglevel error -y $(SRC) -pix_fmt yuv420p10le -strict -1 \
    -f yuv4mpegpipe -
Y4M_444 = ffmpeg -loglevel error -y $(SRC) -pix_fmt yuv444p -strict -1 \
    -f yuv4mpegpipe -
Y4M_422 = ffmpeg -loglevel error -y $(SRC) -pix_fmt yuv422p -strict -1 \
    -f yuv4mpegpipe -
# a scrolling source, for the motion tools (global motion, BRU)
Y4M_SCROLL = ffmpeg -loglevel error -y -f lavfi \
    -i testsrc2=size=352x288:rate=30 \
    -vf "scroll=h=0.01:v=0.005,scale=176:144" -frames:v 10 \
    -pix_fmt yuv420p -f yuv4mpegpipe -
# a static background with a small moving block that stops after 4 frames,
# for backward reference update (BRU): partially static frames, then fully
# static (inactive) frames
Y4M_STATIC = ffmpeg -loglevel error -y -f lavfi -i testsrc2=size=176x144:rate=30 \
    -f lavfi -i color=c=red:size=16x16:rate=30 -filter_complex \
    "[0]trim=end_frame=1,loop=loop=9:size=1:start=0,setpts=N/30/TB[bg];[bg][1]overlay=x='min(8*n\,32)':y=8:shortest=1" \
    -frames:v 10 -pix_fmt yuv420p -f yuv4mpegpipe -
AVMENC = avmenc --cpu-used=8 --end-usage=q --qp=160 --kf-max-dist=10 \
    --limit=10

IVF = \
    av2.420.8bit.ivf \
    av2.420.10bit.ivf \
    av2.444.8bit.ivf \
    av2.422.8bit.ivf \
    av2.mono.ivf \
    av2.still.ivf \
    av2.still.full.ivf \
    av2.tiles.ivf \
    av2.errres.ivf \
    av2.sframe.ivf \
    av2.ras.ivf \
    av2.fwdkf.ivf \
    av2.sef.ivf \
    av2.bridge.ivf \
    av2.explicit.ivf \
    av2.dpb.ivf \
    av2.crop.ivf \
    av2.resize.ivf \
    av2.sb256.ivf \
    av2.lossless.ivf \
    av2.aq.ivf \
    av2.screen.ivf \
    av2.lr.ivf \
    av2.gm.ivf \
    av2.bru.ivf \
    av2.qm.ivf \
    av2.deltaq.ivf \
    av2.opfl.ivf \
    av2.filmgrain.ivf \
    av2.mfh.ivf \
    av2.lcr.ivf \
    av2.ops.ivf \
    av2.timing.ivf \
    av2.color.ivf \
    av2.banding.ivf \
    av2.banding.short.ivf \
    av2.hash.ivf \
    av2.metadata.ivf \
    av2.config.ivf \
    av2.tears.ivf

OBU = av2.420.8bit.obu

# av2C payloads (OutOfBandAV2CodecConfigurationBox, without the box header)
AV2C = av2.420.8bit.av2c av2.tears.av2c

TRACE = $(IVF:=.avmtrace)

# AVM-encoded specimen (1920x800, 335 temporal units)
TEARS ?= $(HOME)/src/media/video/av2/tears_400_avm.ivf
TEARS_MP4 ?= $(HOME)/src/media/video/av2/tears_400_avm.mp4
TEARS_TUS = 8


all: $(IVF) $(OBU) $(AV2C) $(TRACE)

.PHONY: all check clean


av2.420.8bit.ivf:
	$(Y4M) | $(AVMENC) -o $@ -

av2.420.10bit.ivf:
	$(Y4M_10) | $(AVMENC) --bit-depth=10 --input-bit-depth=10 -o $@ -

av2.444.8bit.ivf:
	$(Y4M_444) | $(AVMENC) --i444 -o $@ -

av2.422.8bit.ivf:
	$(Y4M_422) | $(AVMENC) --i422 -o $@ -

av2.mono.ivf:
	$(Y4M) | $(AVMENC) --monochrome -o $@ -

# a single frame: single_picture_header_flag, and the full header variant
av2.still.ivf:
	$(Y4M) | $(AVMENC) --limit=1 -o $@ -

av2.still.full.ivf:
	$(Y4M) | $(AVMENC) --limit=1 --full-still-picture-hdr -o $@ -

# 2x2 tiles in 2 tile groups (tile_start_and_end_present_flag, tile sizes)
av2.tiles.ivf:
	$(Y4M) | $(AVMENC) --tile-columns=1 --tile-rows=1 --num-tile-groups=2 \
	    -o $@ -

# error resilient: every inter frame is a switch frame (OBU_SWITCH)
av2.errres.ivf:
	$(Y4M) | $(AVMENC) --global-error-resilient=1 -o $@ -

# a switch frame, and a random access switch frame (OBU_RAS_FRAME)
av2.sframe.ivf:
	$(Y4M) | $(AVMENC) --enable-sframe=1 --sframe-dist=3 -o $@ -

av2.ras.ivf:
	$(Y4M) | $(AVMENC) --enable-sframe=1 --sframe-dist=3 --sframe-type=1 \
	    -o $@ -

# forward key frames: an open loop key frame (OBU_OPEN_LOOP_KEY), and
# leading tile group and TIP frames
av2.fwdkf.ivf:
	$(Y4M) | $(AVMENC) --enable-fwd-kf=1 --kf-max-dist=5 --kf-min-dist=5 \
	    -o $@ -

# show existing frames (OBU_REGULAR_SEF) for the hidden frames
av2.sef.ivf:
	$(Y4M) | $(AVMENC) --add-sef-for-output=1 -o $@ -

# a bridge frame (OBU_BRIDGE_FRAME), from the AVM resize unit test pattern
av2.bridge.ivf:
	$(Y4M) | $(AVMENC) --resize-mode=5 -o $@ -

# explicit reference frame map, and a 4-slot DPB
av2.explicit.ivf:
	$(Y4M) | $(AVMENC) --explicit-ref-frame-map=1 -o $@ -

av2.dpb.ivf:
	$(Y4M) | $(AVMENC) --dpb-size=4 --explicit-ref-frame-map=1 -o $@ -

# sequence cropping window
av2.crop.ivf:
	$(Y4M) | $(AVMENC) --enable-cropping-window=1 \
	    --crop-win-left-offset=8 --crop-win-right-offset=8 \
	    --crop-win-top-offset=4 --crop-win-bottom-offset=4 -o $@ -

# frame_size_override_flag, frame_size_with_refs()
av2.resize.ivf:
	$(Y4M) | $(AVMENC) --resize-mode=1 --resize-denominator=12 -o $@ -

# 256x256 superblocks
av2.sb256.ivf:
	$(Y4M) | $(AVMENC) --sb-size=256 -o $@ -

# CodedLossless: no deblocking, GDF, CDEF, LR, or CCSO params
av2.lossless.ivf:
	$(Y4M) | $(AVMENC) --lossless=1 -o $@ -

# segmentation_params()
av2.aq.ivf:
	$(Y4M) | $(AVMENC) --aq-mode=1 -o $@ -

# screen content tools, intra block copy
av2.screen.ivf:
	$(Y4M) | $(AVMENC) --tune-content=screen --enable-intrabc=1 \
	    --cpu-used=4 -o $@ -

# lr_params(): loop restoration (pixel classified and non separable
# Wiener filters), at a slow speed
av2.lr.ivf:
	$(Y4M_SCROLL) | $(AVMENC) --enable-restoration=1 --enable-pc-wiener=1 \
	    --enable-wiener-nonsep=1 --cpu-used=1 --limit=4 -o $@ -

# setup_qm_params() (quantizer matrices), and allow_parity_hiding
av2.qm.ivf:
	$(Y4M_SCROLL) | $(AVMENC) --enable-qm=1 --qm-min=4 --qm-max=10 \
	    --enable-tcq=2 -o $@ -

# delta_q_params(): delta quantizers (at a slower speed)
av2.deltaq.ivf:
	$(Y4M_SCROLL) | $(AVMENC) --deltaq-mode=1 --enable-tpl-model=1 \
	    --cpu-used=2 -o $@ -

# frame_opfl_refine_type(): optical flow refinement chosen per frame
av2.opfl.ivf:
	$(Y4M_SCROLL) | $(AVMENC) --enable-opfl-refine=3 --max-drl-refmvs=4 \
	    --max-drl-refbvs=3 -o $@ -

# global_motion_params()
av2.gm.ivf:
	$(Y4M_SCROLL) | $(AVMENC) --enable-global-motion=1 --cpu-used=2 -o $@ -

# backward reference update (BRU): use_bru, bru_inactive, and
# bru_tile_active (it needs --lag-in-frames=0)
av2.bru.ivf:
	$(Y4M_STATIC) | $(AVMENC) --enable-bru=1 --lag-in-frames=0 --cpu-used=4 \
	    --tile-columns=1 -o $@ -

# film grain OBU (film_grain_model()) and film_grain_config()
av2.filmgrain.ivf:
	$(Y4M) | $(AVMENC) --film-grain-test=1 -o $@ -

# multi frame header OBU
av2.mfh.ivf:
	$(Y4M) | $(AVMENC) --enable-mfh-obu-signaling=1 -o $@ -

# layer configuration record, operating point set, and atlas segment OBUs
av2.lcr.ivf:
	$(Y4M) | $(AVMENC) --enable-lcr=1 --enable-operating-point-sets=1 \
	    --enable-atlas=1 -o $@ -

av2.ops.ivf:
	$(Y4M) | $(AVMENC) --enable-operating-point-sets=1 \
	    --num-operating-point-sets=2 -o $@ -

# content interpretation OBU: timing info, and color description
av2.timing.ivf:
	$(Y4M) | $(AVMENC) --timing-info=1 -o $@ -

av2.color.ivf:
	$(Y4M) | $(AVMENC) --color-primaries=bt709 \
	    --transfer-characteristics=bt709 --matrix-coefficients=bt709 \
	    --chroma-sample-position=1 -o $@ -

# scan type metadata, in group and short metadata OBUs (avmenc writes no
# banding hints metadata for these streams: av2.metadata.ivf has them)
av2.banding.ivf:
	$(Y4M) | $(AVMENC) --enable-banding-metadata=1 --scan-type-info=1 \
	    -o $@ -

av2.banding.short.ivf:
	$(Y4M) | $(AVMENC) --enable-banding-metadata=1 --scan-type-info=1 \
	    --use-short-metadata=1 -o $@ -

# decoded frame hash metadata
av2.hash.ivf:
	$(Y4M) | $(AVMENC) --frame-hash=raw --use-per-plane-frame-hash=1 -o $@ -

# metadata units, content interpretation, and buffer removal timing OBUs
# that avmenc does not write: built by ivf_utils.py, and inserted in the
# first 2 temporal units
av2.metadata.ivf: av2.420.8bit.ivf ivf_utils.py
	./ivf_utils.py add-metadata $< $@

# MSDO, layer configuration record, operating point set, atlas segment info
# (all modes), operating point dependent buffer removal timing, quantizer
# matrix, padding, and ICC profile metadata OBUs
av2.config.ivf: av2.420.8bit.ivf ivf_utils.py
	./ivf_utils.py add-config $< $@

# the first temporal units of the AVM-encoded specimen, header only: each
# frame OBU keeps its first 64 payload bytes (all the headers, and the start
# of the single tile), so that the file stays small. It is not decodable.
av2.tears.ivf: $(TEARS) ivf_utils.py
	./ivf_utils.py cut --truncate=64 $(TEARS) $@ 0 $(TEARS_TUS)

# length delimited bitstream format (Annex B), as in an MP4 sample
av2.420.8bit.obu: av2.420.8bit.ivf ivf_utils.py
	./ivf_utils.py to-obu $< $@

# av2C payload built from the configuration OBUs (sequence header) of the
# first temporal unit, and the one of the specimen MP4 file
av2.420.8bit.av2c: av2.420.8bit.ivf ivf_utils.py
	./ivf_utils.py make-av2c $< $@

av2.tears.av2c: $(TEARS_MP4) extract_box.py
	./extract_box.py av2C $< $@

# Syntax element traces, from an AVM decoder instrumented to log every
# bit buffer read (avm_rb_read_*()), every leb128() read
# (avm_uleb_decode()), and the byte blocks it copies without parsing.
# AVM_SRC is copied to AVM_TRACE_DIR, patched, and built there (out of this
# tree).
AVM_SRC ?= $(HOME)/proj/avm
AVM_TRACE_DIR ?= /tmp/avm-rb-trace
AVMDEC_TRACE ?= $(AVM_TRACE_DIR)/build/avmdec
JOBS ?= 8

.PHONY: avmdec-trace

avmdec-trace: $(AVMDEC_TRACE)

$(AVMDEC_TRACE): avm_rb_trace.patch
	\rm -rf $(AVM_TRACE_DIR)/src
	mkdir -p $(AVM_TRACE_DIR)
	rsync -a --exclude build --exclude .git $(AVM_SRC)/ $(AVM_TRACE_DIR)/src/
	patch -d $(AVM_TRACE_DIR)/src -p1 < avm_rb_trace.patch
	cmake -S $(AVM_TRACE_DIR)/src -B $(AVM_TRACE_DIR)/build \
	    -DCMAKE_BUILD_TYPE=Release -DCONFIG_AV2_ENCODER=0 -DENABLE_TESTS=0 \
	    -DENABLE_DOCS=0 -DENABLE_TOOLS=0 -DCMAKE_C_FLAGS=-DAVM_RB_TRACE \
	    -DCMAKE_CXX_FLAGS=-DAVM_RB_TRACE
	cmake --build $(AVM_TRACE_DIR)/build --parallel $(JOBS) --target avmdec

%.ivf.avmtrace: %.ivf
	AVM_RB_TRACE=$@ $(AVMDEC_TRACE) --codec=av2 -o /dev/null $<

# the truncated specimen is not decodable: trace the full file instead (bit
# offsets are relative to each temporal unit, and the headers are the same)
av2.tears.ivf.avmtrace: $(TEARS)
	AVM_RB_TRACE=$@ $(AVMDEC_TRACE) --codec=av2 --limit=$(TEARS_TUS) \
	    -o /dev/null $<

# cross-check the av2obu reads of every stream against its AVM trace
AV2OBU ?= ../build/tools/av2obu

check: $(TRACE)
	./check_trace.py --av2obu $(AV2OBU) $(filter-out av2.tears.ivf,$(IVF))
	# av2.tears.ivf is cut from the stream its trace comes from, with its
	# tile groups truncated: their num_bytes_in_obu values differ
	./check_trace.py --av2obu $(AV2OBU) --ignore-obu-size-values av2.tears.ivf

clean:
	\rm -f $(IVF) $(OBU) $(AV2C) $(TRACE)
