#!/bin/sh
# Downloads the freely distributable DOOM shareware data (v1.9) and checks it is genuine.
set -e
cd "$(dirname "$0")/.." && mkdir -p build && cd build
[ -f doom1.wad ] || { curl -fsSL -o wad.tgz http://deb.debian.org/debian/pool/non-free/d/doom-wad-shareware/doom-wad-shareware_1.9.fixed.orig.tar.gz; tar xzf wad.tgz --strip-components=1 doom-wad-shareware-1.9.fixed/doom1.wad; rm wad.tgz; }
md5sum doom1.wad | grep -q f0cefca49926d00903cf57551d901abe || { echo "doom1.wad is corrupt"; rm -f doom1.wad; exit 1; }
echo "build/doom1.wad OK"
