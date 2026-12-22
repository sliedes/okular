#!/bin/bash
# gui.sh <offscreen|xvfb> <display> <test>
cd /s/build/okular/bin; export HOME=/tmp/h-$1-$3 LANG=C.UTF-8 LC_ALL=C.UTF-8 QT_PLUGIN_PATH=/s/build/okular/bin QT_LOGGING_RULES='*.debug=false' XDG_DATA_DIRS=/usr/local/share:/usr/share XDG_RUNTIME_DIR=/tmp/r-$1-$3; mkdir -p $HOME; mkdir -pm700 $XDG_RUNTIME_DIR
if [ $1 = xvfb ]; then Xvfb :$2 -screen 0 1600x1200x24 >/dev/null 2>&1 & export DISPLAY=:$2 QT_QPA_PLATFORM=xcb; sleep 1; openbox >/dev/null 2>&1 & sleep 1; else export QT_QPA_PLATFORM=offscreen; fi
timeout 100 dbus-run-session -- ./$3 > /s/build/gui-$1-$3.log 2>&1; echo "$1 $3 exit=$?"
