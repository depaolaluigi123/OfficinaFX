# Build environment of the "standard" (Debian 11) and "old_distros" (Debian 10) variants.
ARG BASE
FROM ${BASE}
# These Debian releases have reached their end of life: their packages live in the archive.
RUN . /etc/os-release \
 && case "$VERSION_CODENAME" in buster) sec=buster/updates ;; *) sec="$VERSION_CODENAME-security" ;; esac \
 && rm -f /etc/apt/sources.list.d/* \
 && echo "deb http://archive.debian.org/debian $VERSION_CODENAME main" > /etc/apt/sources.list \
 && echo "deb http://archive.debian.org/debian-security $sec main" >> /etc/apt/sources.list \
 && apt-get update -qq -o Acquire::Check-Valid-Until=false \
 && apt-get install -y -qq --no-install-recommends build-essential binutils git pkg-config \
      libasound2-dev libfreetype6-dev libfontconfig1-dev libx11-dev libxext-dev libxinerama-dev \
      libxrandr-dev libxcursor-dev libxcomposite-dev libxrender-dev libgl1-mesa-dev \
      xvfb xauth fonts-dejavu-core \
 && rm -rf /var/lib/apt/lists/*
COPY requirements.txt /tmp/requirements.txt
RUN pip install -q --disable-pip-version-check --only-binary=:all: --require-hashes -r /tmp/requirements.txt
COPY install_7z.sh /tmp/install_7z.sh
RUN sh /tmp/install_7z.sh
