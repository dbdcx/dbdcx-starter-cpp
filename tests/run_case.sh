#!/usr/bin/env bash
set -euo pipefail

driver=$1
component=$2
case_file=$3
exec "$driver" run "$component" --case "$case_file"
