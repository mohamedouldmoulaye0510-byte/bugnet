#!/bin/bash -eu
# ClusterFuzzLite build script. Runs inside the OSS-Fuzz base-builder image,
# which pre-sets $CC $CXX $CFLAGS $CXXFLAGS $LIB_FUZZING_ENGINE $OUT $SRC.
# Each fuzzer binary must be written to $OUT.
#
# This is the "net": one block per in-scope target. zstd is wired up and
# working. Stubs for other Meta C/C++ targets are left commented — ask Claude
# to flesh out any one of them (each needs its own build invocation).

cd "$SRC/bugnet"

############################################
# Target 1: facebook/zstd (decompression) #
############################################
if [ ! -d zstd ]; then
  git clone --depth 1 https://github.com/facebook/zstd.git
fi
# Build zstd with the fuzzing engine's instrumentation flags.
make -C zstd/lib -j"$(nproc)" libzstd.a CC="$CC" MOREFLAGS="$CFLAGS"
$CC $CFLAGS -I zstd/lib -c fuzz/zstd_decompress_fuzzer.c -o zstd_decompress_fuzzer.o
$CXX $CXXFLAGS zstd_decompress_fuzzer.o zstd/lib/libzstd.a \
    $LIB_FUZZING_ENGINE -o "$OUT/zstd_decompress_fuzzer"

# Optional: ship a seed corpus with the fuzzer (dir named <fuzzer>_seed_corpus.zip).
# (left out here; ClusterFuzzLite will grow its own corpus)

###########################################################
# Target 2+: add more in-scope targets here, one per repo #
#   - facebook/mcrouter  (memcached protocol parser)      #
#   - facebookincubator/fizz (TLS record/handshake parse) #
#   - facebook/mvfst    (QUIC packet parsing)             #
# Each of these needs its own clone + build + harness.    #
# Ask Claude to write the harness and the build block.    #
###########################################################

echo "built fuzzers:" && ls -la "$OUT"
