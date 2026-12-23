# Build environment of the "manylinux2014" variants (CentOS 7 with GCC 10), 64-bit and 32-bit.
ARG BASE
FROM ${BASE}
# The image points CentOS 7 at vault.centos.org, which answers 403 for some metadata:
# use a working copy of the same release.
# The i686 packages are in the altarch part of the vault.
RUN if [ "$(getconf LONG_BIT)" = 32 ]; then \
      vault=https://mirror.rackspace.com/centos-vault/altarch/7.9.2009; arch=i386; disable=; \
    else \
      vault=https://mirror.rackspace.com/centos-vault/7.9.2009; arch=x86_64; disable=--disablerepo=centos-sclo-rh; \
    fi \
 && yum -y -q $disable \
      --setopt=base.baseurl="$vault/os/$arch/" \
      --setopt=updates.baseurl="$vault/updates/$arch/" \
      --setopt=extras.baseurl="$vault/extras/$arch/" \
      --setopt=centosplus.baseurl="$vault/centosplus/$arch/" \
      install alsa-lib-devel freetype-devel fontconfig-devel libX11-devel libXext-devel \
      libXinerama-devel libXrandr-devel libXcursor-devel libXcomposite-devel libXrender-devel \
      mesa-libGL-devel xorg-x11-server-Xvfb xorg-x11-xauth dejavu-sans-fonts which \
 && yum clean all
COPY requirements.txt /tmp/requirements.txt
RUN /opt/python/cp311-cp311/bin/python -m venv /opt/cmake \
 && /opt/cmake/bin/pip install -q --disable-pip-version-check --only-binary=:all: --require-hashes -r /tmp/requirements.txt
ENV PATH=/opt/cmake/bin:$PATH
COPY install_7z.sh /tmp/install_7z.sh
RUN sh /tmp/install_7z.sh
