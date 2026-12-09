#!/bin/sh
set -eu
cd "$(dirname "$0")"
mode=run
lan=
port=8080
while [ "$#" -gt 0 ]; do
    case "$1" in
        --build) mode=--build ;;
        --lan) lan=--lan ;;
        --port) shift; [ "$#" -gt 0 ] || exit 2; port=$1 ;;
        *) echo "Usage: sh start.sh [--build] [--lan] [--port N]"; exit 2 ;;
    esac
    shift
done
set -- --port "$port"
if [ -n "$lan" ]; then set -- "$@" "$lan"; fi
if [ "$mode" = run ] && [ -x ./build/rest_server ]; then exec ./build/rest_server "$@"; fi
if [ "$mode" = run ] && [ "$(uname -s)-$(uname -m)" = Linux-x86_64 ] && [ -f bin/rest_server-linux-x64 ]; then
    glibc=$(getconf GNU_LIBC_VERSION 2>/dev/null || true)
    if echo "$glibc" | awk '{split($2,v,"."); exit !(v[1]>2 || (v[1]==2 && v[2]>=38))}'; then
        chmod u+x bin/rest_server-linux-x64
        exec ./bin/rest_server-linux-x64 "$@"
    fi
fi
mkdir -p build
compiler=${CXX:-c++}
if ! command -v "$compiler" >/dev/null 2>&1; then
    echo "Install a C++17 compiler (GCC or Clang) and the SQLite 3 runtime."; exit 1
fi
case "$(uname -s)" in Darwin) "$compiler" -std=c++17 -O2 -pthread main.cpp -o build/rest_server ;; *) "$compiler" -std=c++17 -O2 -pthread main.cpp -ldl -o build/rest_server ;; esac
exec ./build/rest_server "$@"
