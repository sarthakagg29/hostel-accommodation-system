#!/usr/bin/env bash
# Downloads the web libraries (Crow and Asio) into third_party/.
# Run it once from anywhere:  bash scripts/setup_deps.sh
# Versions are fixed on purpose: Crow 1.2.1.2 works with Asio 1.28 to 1.30.

set -e
cd "$(dirname "$0")/.."

CROW_VERSION="v1.2.1.2"
ASIO_TAG="asio-1-30-2"

mkdir -p third_party/crow

if [ -f third_party/crow/crow_all.h ]; then
    echo "Crow already there, skipping."
else
    echo "Downloading Crow $CROW_VERSION ..."
    curl -fL -o third_party/crow/crow_all.h \
        "https://github.com/CrowCpp/Crow/releases/download/$CROW_VERSION/crow_all.h"
fi

if [ -d third_party/asio ]; then
    echo "Asio already there, skipping."
else
    echo "Downloading Asio ($ASIO_TAG) ..."
    git clone --depth 1 --branch "$ASIO_TAG" \
        https://github.com/chriskohlhoff/asio.git third_party/asio
fi

echo "Done. Now run: cmake -S . -B build && cmake --build build"
