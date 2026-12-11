#!/bin/sh
#
# Louhi - The Distributed Compute Layer
#
# Copyright (C) 2026 Tom Cully <mail@tomcully.com>
# Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
#
# Installs what tools/ci.sh needs, for a fresh debian:trixie container: the
# hosted workflows run it, and so does a trial of them on a build machine. Not
# for a machine that is kept: it pins the stack's packages. Run as root.
#
#   tools/ci-packages.sh [package...]   the named packages as well
#
# The stack's packages come from its apt repository, at the versions
# CMakeLists.txt pins. They are published for arm64 only.

set -eu

top=$(cd "$(dirname "$0")/.." && pwd)

# The version CMakeLists.txt pins for a project ($1).
pinned() {
  version=$(sed -n "s/^ *set(LOUHI_$1_VERSION \"\([0-9.]*\)\" .*/\1/p" "$top/CMakeLists.txt")
  if [ -z "$version" ]; then
    echo "CMakeLists.txt pins no version of $1" >&2
    exit 1
  fi
  echo "$version"
}

dannan=$(pinned DANNAN)
dagda=$(pinned DAGDA)
lugh=$(pinned LUGH)
lir=$(pinned LIR)

# Pinned by preference, not by "package=version": a -dev package needs its
# library at the same version, which apt would otherwise pass over for a newer.
cat > /etc/apt/preferences.d/louhi-ci <<PINS
Package: libdannan*
Pin: version $dannan
Pin-Priority: 1001

Package: libdagda*
Pin: version $dagda
Pin-Priority: 1001

Package: lugh* liblugh*
Pin: version $lugh
Pin-Priority: 1001

Package: liblir*
Pin: version $lir
Pin-Priority: 1001
PINS

export DEBIAN_FRONTEND=noninteractive
apt-get update
apt-get install -y --no-install-recommends ca-certificates curl
curl -fsSLo /etc/apt/sources.list.d/tomcully.sources https://tomcully.com/apt/tomcully.sources
apt-get update
apt-get install -y --no-install-recommends g++ cmake ninja-build git openssl \
  libdannan-dev libdagda-dev lugh-dev liblir-dev dannan-boost1.92-dev \
  libssl-dev libyaml-cpp-dev libgtest-dev "$@"
dpkg-query -W -f '${Package} ${Version}\n' libdannan-dev libdagda-dev lugh-dev liblir-dev
