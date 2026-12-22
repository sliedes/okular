#!/bin/bash
# run inside container: cfg.sh okular | poppler plain|tsan
set -e
case $1 in
okular) cmake -S /s/src/okular -B /s/build/okular -GNinja -DOKULAR_UI=desktop -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTING=ON >/s/build/okular.cfg.log 2>&1;;
poppler) o=(); [ $2 = tsan ] && o=("-DCMAKE_CXX_FLAGS=-fsanitize=thread -O1 -g" "-DCMAKE_C_FLAGS=-fsanitize=thread" "-DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=thread" "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=thread")
 cmake -S ${3:-/s/poppler} -B /s/build/poppler-$2${4} -GNinja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DENABLE_UNSTABLE_API_ABI_HEADERS=ON -DENABLE_QT5=OFF -DENABLE_GLIB=OFF -DENABLE_CPP=OFF -DBUILD_GTK_TESTS=OFF -DBUILD_CPP_TESTS=OFF -DENABLE_GPGME=OFF -DENABLE_NSS3=OFF -DENABLE_LIBCURL=OFF -DENABLE_UTILS=OFF -DCMAKE_INSTALL_PREFIX=/s/inst/poppler-$2 "${o[@]}" >/s/build/poppler-$2${4}.cfg.log 2>&1;;
esac
