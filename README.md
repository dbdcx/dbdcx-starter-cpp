# Write a dbdcx extension in C++

This template builds a single WebAssembly component for native and browser hosts.
[src/greetings.cc](src/greetings.cc) implements three functions.

| Function | What it does | Run its native test |
| --- | --- | --- |
| [`hello(name)`](tests/hello.json) | Scalar. Greet each name and preserve NULLs. | `bazel test //:hello_test` |
| [`words(text)`](tests/words.json) | Table. Split a string into rows. | `bazel test //:words_test` |
| [`word_lengths`](tests/word_lengths.json) | Read a table with one varchar column. Emit each word and its length in Unicode code points. | `bazel test //:word_lengths_test` |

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
bazel test //:native_test
```

The native suite runs each function independently and checks the `words` → `hello` pipeline.
The component is `bazel-bin/greetings.wasm`. To see the output from `words`, run
[the sample call](tests/words.json) with the SDK’s [driver](https://github.com/dbdcx/dbdc-extension-sdk/tree/main/packages/dbdcx-driver).

```sh
bazel run @dbdcx//packages/dbdcx-driver:dbdcx-driver -- \
  run "$PWD/bazel-bin/greetings.wasm" --case "$PWD/tests/words.json"
```

You should see a `word` column with `Ada` and `Grace`. The [pipeline test](tests/native.sh)
feeds that Arrow batch into `hello` and checks both greetings. The driver calls functions directly.
Use a SQL host to run the SQL above.

See [DEVELOPMENT.md](DEVELOPMENT.md) to change a test case, inspect Arrow batches, trace a call
or step through `word_lengths` in LLDB.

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
bazel run @dbdcx//bazel:clang_format  # Format the C++ sources
bazel build -c opt //:greetings       # Optimized bazel-bin/greetings.wasm
```

The pinned SDK provides WebKit for Ubuntu 26.04 and macOS 15 and 26.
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

The [SDK overview](https://github.com/dbdcx/dbdc-extension-sdk/blob/main/docs/overview.md) explains how tasks run.
The [manifest guide](https://github.com/dbdcx/dbdc-extension-sdk/blob/main/docs/design/packaging.md) lists SQL types and logo options.

## Publish to the dbdcx Hub

The [Hub](https://dbdc-extension-hub.pages.dev) lists builds accepted by the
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
