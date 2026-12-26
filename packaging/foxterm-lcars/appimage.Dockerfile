# Build image for the FOXTerm LCARS AppImage.
#
# Ubuntu 22.04 keeps the glibc floor low enough that the AppImage runs on any
# newer distribution.  appimagetool is fetched once and extracted, because the
# tool itself is an AppImage and the container has no FUSE.
FROM ubuntu:22.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
      build-essential \
      cmake \
      ninja-build \
      pkg-config \
      git \
      curl \
      xz-utils \
      ca-certificates \
      file \
      zsync \
      desktop-file-utils \
      libwayland-dev \
      libxkbcommon-dev \
      wayland-protocols \
      libx11-dev \
      libxext-dev \
      libxft-dev \
      libxrender-dev \
      libxrandr-dev \
      libxcursor-dev \
      libxfixes-dev \
      libxi-dev \
      libjpeg-dev \
      zlib1g-dev \
      libbz2-dev \
      liblzma-dev \
      libfreetype-dev \
      libfontconfig1-dev \
    && rm -rf /var/lib/apt/lists/*

ARG APPIMAGETOOL_URL=https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage
RUN curl -fsSL -o /opt/appimagetool.AppImage "$APPIMAGETOOL_URL" \
    && chmod +x /opt/appimagetool.AppImage \
    && cd /opt && /opt/appimagetool.AppImage --appimage-extract >/dev/null \
    && rm -f /opt/appimagetool.AppImage \
    && mv /opt/squashfs-root /opt/appimagetool

WORKDIR /src
