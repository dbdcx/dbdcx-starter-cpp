# Developing this C++ extension

Start with [dbdcx.yaml](dbdcx.yaml) and [src/greetings.cc](src/greetings.cc). [BUILD.bazel](BUILD.bazel)
uses `dbdcx_cc` to package both functions into one WebAssembly component.
Use the [README](README.md) for setup and publishing.

## Changing a function

- Update the manifest, `DBDCX_SCALAR` and `DBDCX_TABLE`, SQL examples and tests together. Keep parameter order,
  types and nullability consistent. The build checks names and kinds. The tests exercise the actual calls.
- Write C++23 for WASI without exceptions. Propagate SDK errors with `co_await` and report invalid input
  with `fail(...)`. Check the Arrow column type, row bounds and NULL bitmap before using nanoarrow’s unsafe accessors.
- In `Hello::evaluate`, append one value per input row, including a NULL for each NULL input.
  Finish the `ArrayBuilder` to surface append errors.
- In `Words`, use the same fields for `describe_call` and the emitted batch. Send task state in a `Buffer`.
  Keep backing storage alive for any borrowed views across a suspension.
- List new sources and headers in `SOURCES`. Use WASI-compatible dependencies in the extension target.
- Use host APIs for I/O. Bound large outputs by emitting batches and check for yields in long loops.

## Verifying changes

- Run `bazel test //:unit_test` when iterating on [the greeting](src/greeting.h).
- Run `bazel run @dbdcx//bazel:clang_format`, then `bazel test //:native_test`.
  [tests/native.sh](tests/native.sh) uses the SDK driver to call the packaged component.
- Add cases in [tests/browser.mjs](tests/browser.mjs) with `run` for tables and `scalar` for scalars.
  Check actual values and cover empty input, NULLs or errors where relevant.
- Run `bazel test //...` before handing off changes. If WebKit is unavailable, use
  `bazel test -- //... -//:browser_test_webkit` and report the skipped browser.

## Updating the SDK

If you configure publishing, keep the commit in `MODULE.bazel` and both workflow references identical.
Compare the root Rust toolchain block and `.bazelversion` with that SDK revision.
Let Bazel regenerate `MODULE.bazel.lock` and review the diff.
Use `.bazelrc.user` for a local checkout, for example `common --override_module=dbdcx=/absolute/path/to/dbdc-extension-sdk`.
Keep machine-specific paths and build outputs out of Git.
