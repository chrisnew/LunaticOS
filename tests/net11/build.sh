#!/bin/sh
# Builds hello and form for 64-bit Windows with .NET 11 inside, with Microsoft's SDK image, into
# .local/net11/out/{hello,form} (about 210 MB; the runtime is Microsoft's: never into Git).
#   tests/net11/build.sh
set -eu
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
mkdir -p "$root/.local/net11/out"
docker run --rm -e HOME=/tmp -e DOTNET_CLI_TELEMETRY_OPTOUT=1 \
    -v "$root/tests/net11:/source:ro" -v "$root/.local/net11/out:/out" mcr.microsoft.com/dotnet/sdk:11.0 sh -ec '
    cp -r /source /tmp/source
    for name in hello form; do
        dotnet publish "/tmp/source/$name" -c Release -r win-x64 --self-contained -o "/out/$name" -v quiet --nologo
    done'
