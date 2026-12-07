#!/bin/bash
# Builds AU (Logic Pro) and VST3 for Apple silicon and installs them. Needs Xcode command line tools and cmake (pip install cmake).
set -e; cd "$(dirname "$0")"
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release -j"$(sysctl -n hw.ncpu)"
killall -9 AudioComponentRegistrar 2>/dev/null || true
auval -v aumu Mtwn Mnas | tail -3
echo "Installed to ~/Library/Audio/Plug-Ins. In Logic: Software Instrument slot > AU Instruments > Mo-Town Audio > The Mo-Town."
