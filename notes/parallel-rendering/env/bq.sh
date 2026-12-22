#!/bin/bash
# build qtbench/stress against: plain | tsan | tsan-2601 | distro
v=$1; cd /s/build; src=/s/poppler; [ $v = tsan-2601 ] && src=/s/poppler-2601; [ $v = tsan-fix ] && src=/s/poppler-fix
F="-std=c++23 -fPIC $(pkg-config --cflags Qt6Gui)"; L="$(pkg-config --libs Qt6Gui) -pthread"
if [ $v = distro ]; then F="$F $(pkg-config --cflags poppler-qt6)"; L="$(pkg-config --libs poppler-qt6) $L"
else F="$F -I$src/qt6/src -I$v/qt6/src -Ipoppler-$v/qt6/src"; L="poppler-$v/qt6/src/libpoppler-qt6.so poppler-$v/libpoppler.so -Wl,-rpath,/s/build/poppler-$v:/s/build/poppler-$v/qt6/src $L"; fi
case $v in tsan*) F="$F -O1 -g -fsanitize=thread";; *) F="$F -O2 -g";; esac
g++ $F /s/bench/qtbench.cpp -o qtbench-$v $L || exit 1
/usr/lib/qt6/libexec/moc /s/stress.cpp -o stress-threads-qt6.moc; g++ $F -I. /s/stress.cpp -o stress-$v $L
