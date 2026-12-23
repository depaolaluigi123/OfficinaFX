# The Linux variants and how to run them in Docker. Sourced after common.sh by
# scripts/linux/build.sh and scripts/test.sh; not meant to be run directly.
#   standard       Debian 11 (glibc 2.31)
#   old_distros    Debian 10 (glibc 2.28)
#   manylinux2014  CentOS 7  (glibc 2.17, maximum compatibility)
# Each variant also exists in a 32-bit (i686) form, named <variant>-32bit, with the same
# Dockerfile and glibc limit. They run as 32-bit containers on a 64-bit kernel.
OFX_LINUX_VARIANTS="standard old_distros manylinux2014"
OFX_LINUX_VARIANTS_32BIT="standard-32bit old_distros-32bit manylinux2014-32bit"

# ofx_variant_bits <variant>: prints 32 or 64. Never use `uname -m` for this: a 32-bit container
# on a 64-bit kernel reports x86_64.
ofx_variant_bits() {
  case "$1" in *-32bit) echo 32 ;; *) echo 64 ;; esac
}

# ofx_linux_variant <variant>: sets BASE_IMAGE, DOCKERFILE, MAX_GLIBC and DOCKER_PLATFORM.
ofx_linux_variant() {
  case "$1" in
    standard)
      BASE_IMAGE="python:3.11-bullseye@sha256:df0bd610af061603b29d63eb82027b64d5a3f15506e39270422b10b2a55079fc"
      DOCKERFILE=debian.Dockerfile; MAX_GLIBC=2.31 ;;
    old_distros)
      BASE_IMAGE="python:3.11-buster@sha256:3a19b4d6ce4402d11bb19aa11416e4a262a60a57707a5cda5787a81285df2666"
      DOCKERFILE=debian.Dockerfile; MAX_GLIBC=2.28 ;;
    manylinux2014)
      BASE_IMAGE="quay.io/pypa/manylinux2014_x86_64@sha256:e5a06e1a1f3c9a10a9521f5885fda1261e061d41110b74290c35696c1bb83820"
      DOCKERFILE=manylinux.Dockerfile; MAX_GLIBC=2.17 ;;
    standard-32bit)
      BASE_IMAGE="i386/python:3.11-bullseye@sha256:84e459ef51b5b190eb6c9823b719469571917a3689d6a140b469091192a40191"
      DOCKERFILE=debian.Dockerfile; MAX_GLIBC=2.31 ;;
    old_distros-32bit)
      BASE_IMAGE="i386/python:3.11-buster@sha256:a5994388234a1352351490662c1dfb9980671c0fd675b88ff51544b01da38f68"
      DOCKERFILE=debian.Dockerfile; MAX_GLIBC=2.28 ;;
    manylinux2014-32bit)
      BASE_IMAGE="quay.io/pypa/manylinux2014_i686@sha256:aaf15e6e34e4d6097067abb8329b4e9a23ea975ac3f973e5b9771956545a6cee"
      DOCKERFILE=manylinux.Dockerfile; MAX_GLIBC=2.17 ;;
    *) ofx_die "unknown Linux variant: $1" ;;
  esac
  DOCKER_PLATFORM=linux/amd64
  [ "$(ofx_variant_bits "$1")" -ne 32 ] || DOCKER_PLATFORM=linux/386
}

# ofx_docker_run <variant> <build|test> [options...]: prepares the image, then runs container.sh in it.
ofx_docker_run() {
  local variant="$1" image="officinafx-build:$1"
  ofx_linux_variant "$variant"
  ofx_info "Preparing the $variant container"
  docker build -q -t "$image" --platform "$DOCKER_PLATFORM" --build-arg BASE="$BASE_IMAGE" \
    -f "$ROOT_DIR/scripts/linux/$DOCKERFILE" "$ROOT_DIR/scripts/linux" || return 1
  local args=(--rm --init --user "$(id -u):$(id -g)" -e HOME=/tmp
    -e OFX_VERSION="$(ofx_version)" -e OFX_MAX_GLIBC="$MAX_GLIBC"
    -e GITHUB_ACTIONS="${GITHUB_ACTIONS:-}" -v "$ROOT_DIR:/src" -w /src)
  if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
    args+=(-v "$GITHUB_STEP_SUMMARY:/tmp/step-summary" -e GITHUB_STEP_SUMMARY=/tmp/step-summary)
  fi
  # linux32 makes a 32-bit container report i686 to CMake, pip and the build tools.
  local launcher=()
  [ "$(ofx_variant_bits "$variant")" -ne 32 ] || launcher=(linux32)
  docker run --platform "$DOCKER_PLATFORM" "${args[@]}" "$image" \
    ${launcher[@]+"${launcher[@]}"} bash scripts/linux/container.sh "$@"
}
