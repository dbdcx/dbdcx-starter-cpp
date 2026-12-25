# Write a dbdcx extension in C++

This template builds a single WebAssembly component for native and browser hosts.
[src/greetings.cc](src/greetings.cc) implements three functions. Each function links to its sample call.

| Function | What it does | Run | Debug | Test |
| --- | --- | --- | --- | --- |
| [`hello(name)`](tests/hello.json) | Scalar. Greet each name and preserve NULLs. | `//:run_hello` | `//:debug_hello` | `//:hello_test` |
| [`words(text)`](tests/words.json) | Table. Split a string into rows. | `//:run_words` | `//:debug_words` | `//:words_test` |
| [`word_lengths`](tests/word_lengths.json) | Read one varchar column and emit each word with its length in Unicode code points. | `//:run_word_lengths` | `//:debug_word_lengths` | `//:word_lengths_test` |

```sql
SELECT hello(word) FROM words('Ada Grace')
```

The two results are `Hello, Ada!` and `Hello, Grace!`. Given the same two words as a table,
`word_lengths` returns the rows `(Ada, 3)` and `(Grace, 5)`.

## Quick start

Choose **Use this template** on GitHub, create a repository with a `main` branch, and clone it.
Run the commands below from the root of your clone.

Install Git and [Bazelisk](https://github.com/bazelbuild/bazelisk) as `bazel`.
On macOS, install the Xcode Command Line Tools. On Ubuntu, install `clang` and `lld`.
Bazel reads [.bazelversion](.bazelversion) and downloads the pinned SDK and toolchains on the first build.
The extension uses C++23 with the WASI SDK. Bazel also uses Rust to build the host tools.

```sh
bazel build //:greetings
bazel run //:run_words
bazel test //:native_test
```

The build produces `bazel-bin/greetings.wasm`. The [`words` case](tests/words.json) prints a `word` column
with `Ada` and `Grace`. The native suite checks each function independently. It also runs a
[pipeline test](tests/native.sh) that feeds the Arrow output of `words` into `hello` and checks both greetings.
The driver calls functions directly. Use a SQL host to run the SQL above.

Each `dbdcx_driver_case` in [BUILD.bazel](BUILD.bazel) generates one row of targets in the table above.
Bazel rebuilds the component as needed and supplies the same input and expected output to each target.
Try tracing `word_lengths`, testing it on its own or stepping through it with LLDB.

```sh
bazel run //:run_word_lengths -- --trace
bazel test //:word_lengths_test
bazel run --config=debug //:debug_word_lengths
```

The last command requires LLDB on your `PATH`. At the prompt, [set a breakpoint](DEVELOPMENT.md#step-through-the-wasm-code-in-lldb)
and type `run`. The development guide also shows how to [inspect Arrow batches](DEVELOPMENT.md#inspect-the-arrow-output)
and [add a case](DEVELOPMENT.md#write-a-regression-test).

## Test and build for release

For a quick edit, change [the greeting](src/greeting.h) and run `bazel test //:unit_test`.
This tests the function on the host without packaging the component.

Bazel downloads the browsers. Before running browser tests for the first time, set up your host.

- On Ubuntu 26.04, run `bazel run @dbdcx//bazel:install_webkit_libraries` to install WebKit’s
  system libraries with `sudo apt-get`.
- On macOS, the SDK’s browser test host needs Bash 4 or newer. Install it with `brew install bash`
  and check that `bash --version` finds the new version. Bazel uses your `PATH` for host tools.

```sh
bazel test //...                      # Native, Chromium, Firefox, WebKit, clang-format
bazel test //:browser_test_chromium   # One browser
bazel test //:hyper_test_chromium     # SQL in Hyper, tests/hyper.mjs
bazel run @dbdcx//bazel:clang_format  # Format the C++ sources
bazel build -c opt //:greetings       # Optimized bazel-bin/greetings.wasm
```

The pinned SDK supports WebKit on Ubuntu 26.04, macOS 15 and 26, and macOS 27 on Apple Silicon.
On other versions, run `bazel test -- //... -//:browser_test_webkit` locally.
[Browser tests](tests/browser.mjs) run the same component as the native tests.
GitHub Actions runs all three browsers on Ubuntu.

## Make it yours

1. Edit [dbdcx.yaml](dbdcx.yaml). Choose a unique extension name, update the title, description and version,
   and describe each function’s parameters, result and SQL examples. Only scalar functions declare `returns`.
2. Change [src/greetings.cc](src/greetings.cc) and register the functions with `DBDCX_SCALAR` and `DBDCX_TABLE`.
   The build checks that names and kinds match the manifest. Test the argument types, result schema,
   values and NULL behavior in [tests](tests/).
3. Replace `greetings` in [BUILD.bazel](BUILD.bazel), [MODULE.bazel](MODULE.bazel),
   [build.yml](.github/workflows/build.yml) and [release.yml](.github/workflows/release.yml).
   Both workflows take the root `dbdcx_cc` target name. The manifest name determines the release filename.
   If you rename the source file, update the debug configuration in [.bazelrc](.bazelrc).
   Update this README, [DEVELOPMENT.md](DEVELOPMENT.md) and [AGENTS.md](AGENTS.md) to match.

The [SDK overview](https://github.com/dbdcx/dbdc-extension-sdk/blob/main/docs/overview.md) explains how extensions yield work to the host.
The [manifest guide](https://github.com/dbdcx/dbdc-extension-sdk/blob/main/docs/design/packaging.md) lists SQL types and logo options.

## Publish to the dbdcx Hub

The [Hub](https://dbdcx.dev) lists builds accepted by the
[registry](https://github.com/dbdcx/dbdc-extension-registry). A GitHub release is the first step.

1. Enable GitHub Actions. Merge your version change into `main` and wait for **Build** to pass.
   Pull requests run tests. Pushes to `main` also produce an optimized, attested artifact.
2. Tag that exact commit with `v` followed by the version in `dbdcx.yaml`. For example, with version
   `0.1.0` and the tested commit checked out, run `git tag v0.1.0` and `git push origin v0.1.0`.
   **Release** checks the version and attaches the attested `<name>-wasm32-wasip1.wasm` to the GitHub release.
3. Clone the registry and follow its [setup instructions](https://github.com/dbdcx/dbdc-extension-registry/blob/main/docs/registry.md#running-it)
   for `uv`, an authenticated `gh` and the SDK manifest tool (`DBDCX_MANIFEST`). For a new extension, add
   its manifest name and GitHub repository to `dbdc-extensions.yaml` in the registry. An entry for this example looks like this.

   ```yaml
   - name: "greetings"
     repository: "your-org/your-repo"
   ```

4. In the registry checkout, substitute your name and version below. Omit the `v` in the version argument.

   ```sh
   ./registry.py add greetings release 0.1.0
   ./registry.py check origin/main
   ```

5. Open a registry pull request with `extensions/greetings.yaml` and any change to `dbdc-extensions.yaml`.
   After a maintainer merges it, the registry verifies and publishes the build for the Hub.

See the [publishing guide](https://github.com/dbdcx/dbdc-extension-sdk/blob/main/docs/design/publishing.md) for attestation checks
and the optional `main` channel.
