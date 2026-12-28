#!/bin/sh
cd "$(dirname "$0")" || exit 1
SC=${SC:-/usr/include/SuperCollider}
k() { tr -d '\n\t ' < ../engine_twins.sc | sed "s/.*$1=#\[\([^]]*\)\].*/\1,N/" | tr ',' '\n' | sed "s/^/$2_/;s/\$/,/;s/^$2_N,\$/N$2/"; }
{ echo "#pragma once"; echo "enum {"; k vk V; echo "};"; echo "enum {"; k gk G; echo "};"; } > keys.h
M=$(sed -n 's/.*\[\([0-9]*\), [0-9]*, \([0-9]*\)\]\[i\].*/-DVOX=\1 -DMEM=\2/p' ../engine_twins.sc)
F="$M -std=c++17 -O3 -funroll-loops --param max-unroll-times=4 -ffast-math -fno-finite-math-only -fno-math-errno -fno-exceptions -fno-rtti -fvisibility=hidden -fno-stack-protector -U_FORTIFY_SOURCE -shared -fPIC -s -I$SC/plugin_interface -I$SC/common"
b() { mkdir -p "$1"; "$2" $F $3 Twins.cpp -o "$1/Twins.so.in" -nodefaultlibs -lm -lc -lgcc && echo "$1 ok"; }
case "${1:-all}" in
  x86_64|all) b x86_64 g++ "-msse3 -mno-mmx" ;;
esac
case "${1:-all}" in
  aarch64|all) b aarch64 aarch64-linux-gnu-g++ "-march=armv8-a -mtune=cortex-a72 -fno-sched-pressure -fsched2-use-superblocks" ;;
esac
case "${1:-all}" in
  armv7l|all) b armv7l arm-linux-gnueabihf-g++ "-march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard -mtune=cortex-a53" ;;
esac
