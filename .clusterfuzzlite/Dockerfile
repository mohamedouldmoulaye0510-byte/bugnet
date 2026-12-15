# ClusterFuzzLite build image. Based on OSS-Fuzz's base-builder, which provides
# the fuzzing toolchain ($CC/$CXX/$CFLAGS/$LIB_FUZZING_ENGINE) and runs build.sh.
FROM gcr.io/oss-fuzz-base/base-builder:latest

RUN apt-get update && apt-get install -y --no-install-recommends make git \
    && rm -rf /var/lib/apt/lists/*

# Copy this repo into the image and build from it.
COPY . $SRC/bugnet
WORKDIR $SRC/bugnet
COPY .clusterfuzzlite/build.sh $SRC/build.sh
