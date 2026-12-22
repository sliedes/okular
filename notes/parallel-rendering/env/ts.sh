#!/bin/bash
# ts.sh <variant> <tag> <prog> args...   ; collects unique race summaries
v=$1; tag=$2; shift 2; export QT_QPA_PLATFORM=offscreen LANG=C.UTF-8 HOME=/tmp/h-ts TSAN_OPTIONS="halt_on_error=0 exitcode=66 history_size=4 suppressions=/s/supp.txt log_path=/s/tsan/$v.$tag"
p=$1; shift; rm -f /s/tsan/$v.$tag.*; timeout 50 setarch -R /s/build/$p-$v "$@" >/s/tsan/$v.$tag.out 2>&1; e=$?
echo "$v $tag exit=$e reports=$(cat /s/tsan/$v.$tag.[0-9]* 2>/dev/null | grep -c '^WARNING: Thread') $(grep threads= /s/tsan/$v.$tag.out | tail -1)"
cat /s/tsan/$v.$tag.[0-9]* 2>/dev/null | grep ^SUMMARY | sed 's/.*data race //' | sort | uniq -c | sort -rn | head -12
