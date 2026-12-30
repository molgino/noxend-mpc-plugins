#!/bin/sh
# Desktop tests for MPC Overwitch (no hardware needed). Run from the project folder.
set -e
mkdir -p /tmp/fakesys/1-1
printf '1935\n' > /tmp/fakesys/1-1/idVendor; printf '0b34\n' > /tmp/fakesys/1-1/idProduct
printf '1\n' > /tmp/fakesys/1-1/busnum; printf '4\n' > /tmp/fakesys/1-1/devnum
g++ -O2 -std=c++17 -Isrc tests/sim_stream.cpp -o /tmp/ow_sim && /tmp/ow_sim | tail -1
g++ -O2 -std=c++17 -pthread -Isrc tests/engine_smoke.cpp -o /tmp/ow_smoke -ldl && /tmp/ow_smoke | tail -1
g++ -O2 -std=c++17 -fPIC -shared -fvisibility=hidden -DLIB -Isrc tests/two_libs.cpp -o /tmp/ow_liba.so -pthread
g++ -O2 -std=c++17 -fPIC -shared -fvisibility=hidden -DLIB -Isrc tests/two_libs.cpp -o /tmp/ow_libb.so -pthread
g++ -O2 -std=c++17 tests/two_libs.cpp -o /tmp/ow_two -ldl -pthread && /tmp/ow_two /tmp/ow_liba.so /tmp/ow_libb.so
g++ -O2 -std=c++17 -pthread -I../../framework tests/midi_test.cpp -o /tmp/ow_midi -ldl && OB_MIDI_DEV=/tmp/ow_midi.out /tmp/ow_midi | tail -1
# 0.7: Digitone II track controls (CC out on MIDI Ch only, no burst on channel change, track CC, SEND ALL).
rm -f /tmp/ow_dn2.out
g++ -O1 -g -std=c++17 -pthread -fsanitize=address,undefined -I../../framework -Isrc tests/dn2_cc_test.cpp -o /tmp/ow_dn2 -ldl && rm -f /tmp/ow_dn2.in && mkfifo /tmp/ow_dn2.in && OB_MIDI_DEV=/tmp/ow_dn2.out UB_MIDI_IN=/tmp/ow_dn2.in /tmp/ow_dn2 | tail -3
