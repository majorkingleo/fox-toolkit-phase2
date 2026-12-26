# Build image for the FOXTerm LCARS Windows zip.
#
# Fedora packages the MinGW C++ runtime, zlib and libjpeg together, and keeps
# the runtime DLLs in separate packages, which are listed explicitly here.
FROM fedora:42

RUN dnf -y install \
      git \
      cmake \
      ninja-build \
      gcc-c++ \
      zip \
      unzip \
      tar \
      xz \
      curl \
      file \
      mingw64-filesystem \
      mingw64-gcc-c++ \
      mingw64-libstdc++ \
      mingw64-libgcc \
      mingw64-zlib \
      mingw64-libjpeg-turbo \
    && dnf clean all

WORKDIR /src
RUN x86_64-w64-mingw32-g++ --version | head -1 \
    && ls /usr/x86_64-w64-mingw32/sys-root/mingw/bin/*.dll >/dev/null
