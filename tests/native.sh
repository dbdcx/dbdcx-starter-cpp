#!/usr/bin/env bash
set -euo pipefail

driver=$1
component=$2

# Feed the Arrow batch from words directly to hello, as a SQL engine would.
"$driver" run "$component" --case "$3" --output-dir "$TEST_TMPDIR/words"
cat > "$TEST_TMPDIR/hello.json" <<'JSON'
{
  "function": "hello",
  "kind": "scalar",
  "arguments": [{ "input": "words/000000.arrow" }]
}
JSON

"$driver" run "$component" --case "$TEST_TMPDIR/hello.json" > "$TEST_TMPDIR/actual"
diff -u - "$TEST_TMPDIR/actual" <<'EXPECTED'
result
Hello, Ada!
Hello, Grace!
EXPECTED
