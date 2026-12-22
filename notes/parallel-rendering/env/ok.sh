#!/bin/bash
export HOME=/tmp/h-ok LANG=C.UTF-8 QT_QPA_PLATFORM=offscreen QT_PLUGIN_PATH=/s/build/okular/bin LD_LIBRARY_PATH=/s/build/okular/bin XDG_RUNTIME_DIR=/tmp/r-ok; mkdir -p $HOME; mkdir -pm700 $XDG_RUNTIME_DIR
exec /s/build/okular/bin/okbench "$@"
