#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

if [ ! -x "./eventflow_server" ]; then
  echo "Error: ./eventflow_server not found. Build the backend first."
  exit 1
fi

./eventflow_server --reset-admin
