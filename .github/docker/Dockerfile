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
      gnupg \
      graphviz \
      libunittest++-dev \
      pkg-config \
      && rm -rf /var/lib/apt/lists/*

# libmodbusepsi is only provided by the Piduino APT repository
COPY piduino-key.asc /tmp/
RUN gpg --dearmor < /tmp/piduino-key.asc > /usr/share/keyrings/piduino-archive-keyring.gpg && \
    echo "deb [signed-by=/usr/share/keyrings/piduino-archive-keyring.gpg] http://apt.epsilonrt.fr bookworm piduino" \
      > /etc/apt/sources.list.d/piduino.list && \
    apt-get update && \
    apt-get install -y --no-install-recommends libmodbusepsi-dev && \
    rm -rf /var/lib/apt/lists/*

WORKDIR /workspace
