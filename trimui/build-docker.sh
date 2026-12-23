#!/bin/sh
# Builds CUT-UP for the stock TrimUI system (ARM64, the Brick's chip). Built on an
# older Debian (bullseye) so it runs on the system's older libraries too.
# Needs third/ffmpeg-arm64 first (trimui/build-ffmpeg.sh).
set -e
cd "$(dirname "$0")/.."
docker run --rm --platform linux/arm64 -v "$PWD":/src -w /src public.ecr.aws/docker/library/debian:bullseye sh -c '
  rm -f /etc/apt/sources.list.d/*
  try() {
    printf "%s\n" "$@" > /etc/apt/sources.list
    echo "--- trying: $*"
    apt-get -o Acquire::Check-Valid-Until=false update -qq &&
    apt-get install -y -qq gcc make libsdl2-dev >/dev/null
  }
  try "deb http://deb.debian.org/debian bullseye main" "deb http://archive.debian.org/debian-security bullseye-security main" ||
  try "deb http://archive.debian.org/debian bullseye main" "deb http://archive.debian.org/debian-security bullseye-security main" ||
  try "deb http://deb.debian.org/debian bullseye main" "deb http://deb.debian.org/debian-security bullseye-security main" ||
  { echo "no working package source for bullseye"; exit 1; }
  make clean && make trimui
  # run it here, on the same kind of chip: the real program for a moment, then one whole photo with the pretend camera
  export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
  mkdir -p /tmp/a && cd /tmp/a && { timeout -s INT 15 /src/dist/Apps/CUTUP/cutup || true; } && grep -q closed cutup-log.txt
  if [ -f /src/photos/a.raw ]; then
    cd /src && make pretend && mkdir -p /tmp/b && cd /tmp/b
    PICS=/src/photos/a.raw SCRIPT=/src/test/arm.txt timeout 900 /src/pretend && ls people/0001.who
  fi'
echo
echo "Done: dist/Apps"
