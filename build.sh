#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
cc -O2 -Wall -Wextra -Werror -fPIC -fvisibility=hidden -shared -pthread \
  -Wl,-z,relro,-z,now \
  -o native/libsunbird_camprobe.so native/camprobe.c
sha256sum native/libsunbird_camprobe.so
file native/libsunbird_camprobe.so
