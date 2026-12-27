# Image used to build the Debian packages, for amd64, arm64 and armhf (--platform)
FROM debian:bookworm

RUN apt-get update && \
    apt-get install -y --no-install-recommends \
      build-essential \
      ca-certificates \
      cmake \
      doxygen \
      fakeroot \
      git \
      graphviz \
      && rm -rf /var/lib/apt/lists/*

WORKDIR /workspace
