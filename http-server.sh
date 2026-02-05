#!/bin/sh
#
# Use this script to run your program LOCALLY.
#
# Note: Changing this script WILL NOT affect how CodeCrafters runs your program.
#
# Learn more: https://codecrafters.io/program-interface

set -e  # Exit early if any commands fail

mkdir -p build
sources=$(find src -name '*.c' | tr '\n' ' ')
gcc -o build/http-server -I src $sources -lz
exec $(dirname "$0")/build/http-server "$@"
