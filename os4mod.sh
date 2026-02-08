#!/bin/bash

TARGET_DIR="$1"
MODULE_SIZE="$2"
MODULE_COUNT="$3"
ORIGINAL_DIR=$(pwd)

cleanup() {
  cd "${ORIGINAL_DIR}" >/dev/null 2>&1
  rm -f "${TARGET_DIR}/os4mod.c" "${TARGET_DIR}/os4mod.h" "${TARGET_DIR}/Makefile"
}

trap cleanup EXIT

mkdir -p "${TARGET_DIR}" || { echo "Failed"; exit 1; }

cp os4mod.c os4mod.h Makefile "${TARGET_DIR}" || { echo "Failed"; exit 1; }

cd "${TARGET_DIR}" || { echo "Failed"; exit 1; }

touch os4mod.c os4mod.h Makefile

make || { echo "Failed"; exit 1; }

insmod os4mod.ko size="${MODULE_SIZE}" count="${MODULE_COUNT}" || { echo "Failed"; exit 1; }

make clean || { echo "Failed"; exit 1; }

echo "Completed"
