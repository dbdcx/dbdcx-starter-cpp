# Develop a dbdcx extension in C++

Run these commands from your clone after [installing the build tools](README.md#quick-start).
Bazel builds the component and the SDK tools. You can run all the tests without a database,
Python installation or separate SDK checkout.

## Pick the shortest useful test

| When you change… | Run | What it checks |
| --- | --- | --- |
| [The greeting helper](src/greeting.h) | `bazel test //:unit_test` | Ordinary C++ code on your machine |
| `hello` | `bazel test //:hello_test` | One scalar result per input row, including NULLs |
| `words` | `bazel test //:words_test` | A string argument becomes a single batch of words |
| `word_lengths` | `bazel test //:word_lengths_test` | Input batches become `word` and `length` columns |
| Composition | `bazel test //:pipeline_test` | [The Arrow output of `words` feeds `hello`](tests/native.sh) |
| The manifest or shared code | `bazel test //:native_test` | All four native cases on Wasmtime |
| Browser behavior | `bazel test //:browser_test_chromium` | Actual Wasm execution in Chromium |

The native targets rebuild the component when necessary. Use
`bazel test --test_output=all //:word_lengths_test` to see the driver's output even on success.
Bazel also writes it to `bazel-testlogs/word_lengths_test/test.log`.

Before pushing, run `bazel run @dbdcx//bazel:clang_format` and `bazel test //...`.
The full suite includes clang-format, Chromium, Firefox and WebKit.
See the [browser prerequisites](README.md#test-and-build-for-release).
If your platform lacks WebKit, run `bazel test -- //... -//:browser_test_webkit`. CI runs all browsers.

## Reproduce a call and read the trace

Each `dbdcx_driver_case` in [BUILD.bazel](BUILD.bazel) pairs the component with a JSON call and its fixtures.
Bazel rebuilds the component and the [driver](https://github.com/dbdcx/dbdc-extension-sdk/tree/8d746a533516e4482bcf1581fc714c7c752571f5/packages/dbdcx-driver)
as needed. Run, debug and test targets all check the case’s `expected` values.

| Case | Print rows | Open in LLDB |
| --- | --- | --- |
| [Scalar](tests/hello.json) | `bazel run //:run_hello` | `bazel run --config=debug //:debug_hello` |
| [Generated table](tests/words.json) | `bazel run //:run_words` | `bazel run --config=debug //:debug_words` |
| [Table input](tests/word_lengths.json) | `bazel run //:run_word_lengths` | `bazel run --config=debug //:debug_word_lengths` |

Pass driver options after `--`. The following command traces how the worker consumes the table input.

```sh
bazel run //:run_word_lengths -- --trace
```

Expect five rows in two batches. The first contains `Ada` and `Grace` with lengths 3 and 5.
The second contains `Zoë`, the empty string and NULL with lengths 3, 0 and NULL.
`--trace` writes scheduler events, guest logs and I/O activity to stderr.
In this example, look for `Describe`, `Run`, a worker and two output events.
If execution stops after the first batch, check the loop around `next_input` in [`measure_words`](src/greetings.cc).

Use `bazel test //:native_test` for all three cases and the `words` → `hello` pipeline.
To try additional JSON files in [tests/](tests/) before registering them in Bazel, build once and
run the driver’s directory suite. It takes explicit paths to the component and the cases.

```sh
bazel build //:greetings
bazel run @dbdcx//packages/dbdcx-driver:dbdcx-driver -- \
  test "$PWD/bazel-bin/greetings.wasm" --cases "$PWD/tests"
```

## Inspect the Arrow output

Text output renders NULL and the empty string alike. Use `--output-dir` to save each emission
as an Arrow IPC stream. Choose a new or empty directory. Relative paths start where you invoked Bazel.
The optional last command uses [uv](https://docs.astral.sh/uv/) and PyArrow to print the second batch
with its types and NULLs.

```sh
out=$(mktemp -d)
bazel run //:run_word_lengths -- --output-dir "$out"
uv run --python 3.12 --with pyarrow==21.0.0 python -c \
  'import pyarrow as pa, sys; print(pa.ipc.open_stream(sys.argv[1]).read_all())' "$out/000001.arrow"
```

If the driver reports `batch 1 differs`, compare `000001.arrow` with the second batch
in [the expected data](tests/make_fixtures.py). Check column names, types, nullability,
row order and batch boundaries. The native cases use the driver's default parallelism of one.
For multi-worker tests, account for output arriving in different orders.

## Step through the Wasm code in LLDB

Install the native LLDB for your host and check `lldb --version`. The [debug configuration](.bazelrc)
keeps DWARF source information and turns off optimization for `greetings.cc`.
The `debug_word_lengths` target opens LLDB with the case selected and Wasmtime’s JIT registration enabled.

```sh
bazel run --config=debug //:debug_word_lengths -- --trace
```

Set a breakpoint on the UTF-8 byte check in `measure_words` (the lambda on line 96 in
the starter). Use the current line of `std::ranges::count_if` if the file has changed.

```text
(lldb) breakpoint set --file greetings.cc --line 96
(lldb) run
(lldb) frame info
(lldb) frame variable c
(lldb) continue
(lldb) frame variable c
(lldb) breakpoint disable
(lldb) continue
(lldb) quit
```

The first two stops show `c = 'A'` and `c = 'd'` from `Ada`. A UTF-8 continuation byte
does not start a new code point, so `Zoë` has length 3. Inspect the byte directly.
Apple LLDB can report line-table errors while loading the JIT code. Check for the stop at the lambda.
Avoid expanding `batch` on the LLDB bundled with Xcode 26.5 because its C++ formatter can crash on nested Wasm objects.

A pending breakpoint at startup is normal. Wasmtime registers the code when it compiles the guest.
If the breakpoint never resolves, check the line number and rerun the target with `--config=debug`.
For a trap, use the run target with the driver’s `--debug` option to see guest stderr and a Wasm backtrace
without opening LLDB.

```sh
bazel run //:run_word_lengths -- --debug --trace
```

For invalid input, return `fail(...)` from the coroutine before using unsafe Arrow accessors.

## Write a regression test

1. Copy the closest case. [`words.json`](tests/words.json) takes a constant. [`hello.json`](tests/hello.json)
   uses one Arrow stream for the varying scalar arguments. [`word_lengths.json`](tests/word_lengths.json)
   passes a table argument. Fixture paths are relative to the JSON file.
2. Set `expected.rows` and `expected.batches`. Add an `expected.output` stream to check actual values
   and schema. Write the expected rows by hand in [`make_fixtures.py`](tests/make_fixtures.py),
   run `uv run --python 3.12 tests/make_fixtures.py` and commit the regenerated streams with the script.
3. Copy a `dbdcx_driver_case` in [BUILD.bazel](BUILD.bazel). Set `case` to the new JSON file and list
   every file it reads under `fixtures`, including expected output. Give it a case name without a `_test`
   suffix. For example, `name = "empty_words"` generates `//:run_empty_words`, `//:debug_empty_words` and
   `//:empty_words_test`. Add `:empty_words_test` to `native_test` and run `bazel test //:empty_words_test`
   to check that it catches the regression.
4. For a browser case, add an `it` block in [tests/browser.mjs](tests/browser.mjs).
   Use `scalar` for rows of scalar arguments and `run` for a table function with constant arguments.
   The pinned browser helper cannot supply an Arrow table input. Exercise that path in the native driver.

### Mock an HTTP request

For a function that calls the host HTTP API, add an `http` field to its case. For example, a function
that requests `https://example.test/words` can use this fixture.

```json
{
  "http": [
    { "method": "GET", "url": "https://example.test/words", "status": 200, "body": "Ada Grace" }
  ]
}
```

The driver matches the first exact method and URL. An unmatched request fails locally.
For a larger response, use `body_file` and list the file in `fixtures`. Add `delay_ms` to exercise a wait.

## Add a function

1. Add its signature to [dbdcx.yaml](dbdcx.yaml). Use `returns` for scalars. For a table input,
   declare the parameter with `kind: table_input`. Table functions describe their result schema in code.
2. In [src/greetings.cc](src/greetings.cc), follow `Hello` for a scalar, `Words` for a table generated from a string
   or `WordLengths` for a table transform. Register the new name with `DBDCX_SCALAR` or `DBDCX_TABLE`.
3. For a transform, describe each input and consume it by its zero-based index among the table inputs.
   A pipelined worker can emit rows while reading. A breaking input must finish before output starts.
   Validate the incoming columns, handle NULLs and keep reading until the host signals the end.
4. Add a native case. Build and inspect the embedded manifest if the host sees an unexpected signature.

```sh
bazel build //:greetings
bazel run @dbdcx//packages/dbdcx-manifest:manifest -- print "$PWD/bazel-bin/greetings.wasm"
```

## Change dependencies or the SDK

Add a compatible Bazel module with `bazel_dep` in [MODULE.bazel](MODULE.bazel) and list the
library label in `deps` on `dbdcx_cc`. If the greeting helper needs it too, add the label to
the `cc_test`. Build `//:greetings` as well as running the host test. The component uses C++23
for WASI with exceptions disabled. Use host APIs for network or file access.

To work against a local SDK, add this line to the ignored `.bazelrc.user` with your absolute path.

```text
common --override_module=dbdcx=/absolute/path/to/dbdc-extension-sdk
```

Remove the override and rerun the tests against the pinned SDK before pushing. For an SDK upgrade,
update the commit in [MODULE.bazel](MODULE.bazel), [build.yml](.github/workflows/build.yml) and
[release.yml](.github/workflows/release.yml) together. Update the driver link in this guide. Compare the toolchain versions and
[.bazelversion](.bazelversion) with the SDK, then review the regenerated lockfile.
