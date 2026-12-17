# japic

**JavaScript API for C** — an engine-agnostic, versioned C ABI and CMake integration layer for JavaScript native plugins and embedded application scripting, with a built-in default-deny permission model.

Write your native bindings once in pure C, and run them across **QuickJS**, **Hermes**, **JerryScript**, **Duktape**, **Moddable XS**, **LibJS**, and **Espruino**—either as dynamically loaded shared plugins (`.dll` / `.so` / `.dylib`) or as host application APIs exposed to embedded scripts.

---

## Why japic?

In the embedded JavaScript ecosystem, every engine exposes a fundamentally different native API: reference-counted handles (QuickJS, JerryScript), C++ JSI objects (Hermes), or Lua-style stacks (Duktape). Switching engines as a project grows—or supporting multiple runtimes at once—typically requires rewriting native bindings and build scripts from scratch.

`japic` solves this at both the **ABI** and **build-system** layers:

1. **Portable Native Plugins & App Scripting:** Expose host application features to JavaScript—or ship standalone shared plugins—using only `include/japic.h`. Engine-specific adapters bridge each runtime's native API to a single stable C VTable.
2. **Swap Engines by Changing CMake Options:** Drop `japic` into your CMake project and turn on an engine option (such as `-DJAPIC_ENABLE_QUICKJS=ON -DJAPIC_FETCH_QUICKJS=ON`). `japic` fetches and builds the JavaScript engine together with the framework so your application can link it directly. Migrating to another engine later is a matter of switching CMake options rather than rewriting your binding layer.
3. **Security-First by Default:** Unlike host APIs that assume fully trusted local execution, `japic` embeds a **default-deny permission context** (`japic_permissions_t`) directly into the runtime environment so host-provided OS plugins can enforce filesystem and network boundaries consistently across engines.
4. **One CLI Across Engines:** The common CLI contract lets you choose the JavaScript engine that best fits the deployment—server, desktop, sandboxed worker, or embedded device—while retaining the same evaluation, permission, bundling, and lifecycle concepts.

---

## Embedding in a CMake Application

Applications adopting JavaScript as a scripting engine can include `japic` via `add_subdirectory()` or `FetchContent`, enable the desired engine option, and link the corresponding target:

```cmake
# Example: embed japic with QuickJS fetched automatically
set(JAPIC_ENABLE_QUICKJS ON CACHE BOOL "" FORCE)
set(JAPIC_FETCH_QUICKJS ON CACHE BOOL "" FORCE)
add_subdirectory(external/japic)

add_executable(my_app src/main.c src/app_bindings.c)
target_link_libraries(my_app PRIVATE japic_quickjs)

```

Because `src/app_bindings.c` only depends on `japic.h`, migrating `my_app` to another JavaScript engine later only requires changing the CMake engine options and linked adapter target:

* **QuickJS:** `-DJAPIC_ENABLE_QUICKJS=ON -DJAPIC_FETCH_QUICKJS=ON` → link `japic_quickjs`
* **Hermes:** `-DJAPIC_ENABLE_HERMES=ON -DJAPIC_FETCH_HERMES=ON` → link `japic_hermes`
* **JerryScript:** `-DJAPIC_ENABLE_JERRYSCRIPT=ON -DJAPIC_FETCH_JERRYSCRIPT=ON` → link `japic_jerryscript`
* **Duktape:** `-DJAPIC_ENABLE_DUKTAPE=ON -DJAPIC_FETCH_DUKTAPE=ON` → link `japic_duktape`
* **Moddable XS:** `-DJAPIC_ENABLE_XS=ON -DJAPIC_FETCH_XS=ON` → link `japic_xs`
* **LibJS:** `-DJAPIC_ENABLE_LIBJS=ON -DJAPIC_FETCH_LIBJS=ON` → link `japic_libjs`
* **Espruino:** `-DJAPIC_ENABLE_ESPRUINO=ON -DJAPIC_FETCH_ESPRUINO=ON` → link `japic_espruino`

---

## Standard Library

`japic` provides an opt-in standard library inspired by Deno. Its public API
uses Deno-compatible names and behavior where practical, including filesystem,
path, network-permission, environment, encoding, time, and process helpers.
The implementation is exposed through the common `japic` C ABI, so the same
standard-module contract can be hosted by each supported JavaScript engine.

Standard modules are enabled independently from engine selection. Set
`JAPIC_BUNDLE_STD=ON` first, then enable only the features required by the
application:

```sh
cmake -S . -B build-std \
  -DJAPIC_BUNDLE_STD=ON \
  -DJAPIC_BUNDLE_STD_FS=ON \
  -DJAPIC_BUNDLE_STD_PATH=ON \
  -DJAPIC_BUNDLE_STD_ENCODING=ON
```

Feature switches are rejected unless `JAPIC_BUNDLE_STD=ON` is also set.
The standard namespace defaults to `japic@std/` and can be overridden with
`-DJAPIC_STD_BASE="myapp@std/"`.

The available feature switches are:

| Switch | Module | Main API |
| --- | --- | --- |
| `JAPIC_BUNDLE_STD_FS` | `std/fs` | File I/O, directories, metadata |
| `JAPIC_BUNDLE_STD_PATH` | `std/path` | Path joining and normalization |
| `JAPIC_BUNDLE_STD_NET` | `std/net` | Permission-checked host validation |
| `JAPIC_BUNDLE_STD_ENV` | `std/env` | Environment variable access |
| `JAPIC_BUNDLE_STD_BASE64` | `std/base64` | Base64 encode/decode |
| `JAPIC_BUNDLE_STD_PROCESS` | `std/process` | `cwd`, `pid`, and `platform` |
| `JAPIC_BUNDLE_STD_TIME` | `std/time` | Wall-clock and monotonic time |
| `JAPIC_BUNDLE_STD_ENCODING` | `std/encoding` | UTF-8 and `Uint8Array` conversion |

Standard-library implementations live under `std/` (for example,
`std/fs/japic_std_fs.c`); `examples/` contains standalone demonstration
plugins and is not the source of the bundled standard library.

The standard filesystem bundle follows Deno's filesystem naming: it provides
`readTextFile()` as a Promise-returning API, `readTextFileSync()`,
`writeTextFileSync()`, and `mkdirSync()`, while retaining the legacy
`readFile()` alias. The current asynchronous implementation performs the
permission-checked read synchronously and resolves the Promise immediately;
an engine scheduler can replace this with true asynchronous I/O later.
The bundle also exposes `stat()` and `statSync()` with `isFile`,
`isDirectory`, `size`, and `mtimeMs` fields.
`writeTextFile()` and `mkdir()` provide Promise-returning counterparts to the
synchronous write and directory-creation APIs.

The standard path bundle is enabled with `JAPIC_BUNDLE_STD_PATH=ON` and
provides `join()`, `resolve()`, `normalize()`, `basename()`, `dirname()`,
`extname()`, and `isAbsolute()`. These operations use lexical normalization
and do not access the filesystem. The path bundle is currently covered by
QuickJS, Hermes, Duktape, and JerryScript smoke tests.

The standard network bundle is enabled with `JAPIC_BUNDLE_STD_NET=ON` and
provides `checkHost(hostAndOptionalPort)`. It performs the same default-deny
permission check as the network plugin without opening a socket; embedded NUL
bytes are rejected before the host string reaches the permission layer.

The standard environment bundle is enabled with `JAPIC_BUNDLE_STD_ENV=ON` and
provides Deno-style `get(name)` and `has(name)` helpers. Missing variables are
represented as `undefined`, and embedded NUL bytes in variable names are
rejected. The direct smoke coverage currently includes QuickJS, Duktape,
JerryScript, and Hermes; LibJS and Espruino targets are also defined for
environments where their engine builds are available.

The standard Base64 bundle is enabled with `JAPIC_BUNDLE_STD_BASE64=ON` and
provides `encode(text)` and `decode(text)`. `encode()` returns a Base64 string;
`decode()` returns a `Uint8Array` and rejects malformed input. Direct smoke
tests cover QuickJS, Duktape, JerryScript, and Hermes; LibJS and Espruino
targets are also defined for environments where their engine builds are
available.

The standard process bundle is enabled with `JAPIC_BUNDLE_STD_PROCESS=ON` and
currently provides `cwd()`, `pid()`, and `platform()` through the
`japicStdProcess` export. Direct smoke targets are defined for QuickJS,
Duktape, JerryScript, Hermes, LibJS, and Espruino when their engine builds
are available.

The standard time bundle is enabled with `JAPIC_BUNDLE_STD_TIME=ON` and
provides `now()` for Unix epoch milliseconds and `monotonicNow()` for a
monotonic millisecond clock. Direct smoke targets are defined for QuickJS,
Duktape, JerryScript, Hermes, LibJS, and Espruino when their engine builds are
available.

The standard encoding bundle is enabled with `JAPIC_BUNDLE_STD_ENCODING=ON`.
It provides UTF-8 `encode(text)` and `decode(bytes)` operations using
`Uint8Array`; malformed UTF-8 is rejected. Direct smoke tests cover QuickJS,
Duktape, JerryScript, and Hermes. LibJS and Espruino targets are also defined
where their engine builds are available.

## Command-Line Interface

`japic` provides a common command-line experience across its seven supported
JavaScript engines. You can choose the engine that best fits the application
without changing the basic invocation model or the permission vocabulary.
CLI frontends are enabled by default with `JAPIC_BUILD_CLI=ON` and accept
either inline source or a script file:

```sh
japic_<engine>_cli --eval "1 + 1"
japic_<engine>_cli --file app.js
```

Native capabilities are selected at startup. For example:

```sh
japic_quickjs_cli \
  --allow-fs ./data \
  --allow-net example.com:443 \
  --bundle std/fs \
  --plugin ./build/libmy_plugin.so \
  --file app.js
```

Startup options take precedence over requests made by the script. In
particular, a script cannot use a standard module or native plugin to widen
the filesystem or network permissions selected by the CLI. Permissions are
default-deny, and `--allow-fs` / `--allow-net` add only the explicitly named
rules.

`--bundle std/NAME` enables a compiled standard module before script
evaluation. `--plugin PATH` loads a native plugin before the script starts;
the plugin exports are made available through the engine's CLI convention and
are shut down and unloaded during teardown. Multiple plugins are collected in
`japicPlugins.<plugin-name>`; `japicPlugin` remains an alias for the most
recently loaded plugin. Both options may be repeated.
An engine or module that does not implement the requested hook fails
explicitly instead of being silently ignored.

The current hook coverage is:

| Engine | `--bundle` | `--plugin` |
| --- | --- | --- |
| QuickJS | Supported | Supported |
| Duktape | Supported | Supported |
| JerryScript | Supported | Supported |
| LibJS | Supported when the Lagom build is available | Supported when the Lagom build is available |
| Hermes | Supported when the JSI adapter and selected module are available | Supported when the JSI adapter is available |
| Espruino | Supported when the generated embed adapter and selected module are available | Supported when the generated embed adapter is available |
| Moddable XS | Supported when the XS adapter and selected module are available | Supported when the XS adapter is available |

All frontends share the same option parser, validation, exit-code policy, and
lifecycle contract. Engine-specific adapters are responsible only for runtime
initialization, evaluation, publication, and cleanup. The current direct-mode
CTest coverage exercises inline evaluation, file evaluation, permission
options, standard-module bundling, plugin loading, and invalid-input failure
paths; additional engine frontends use the same contract as their builds
become available.

The asynchronous standard-FS entries require an engine Promise implementation
and a way to service its pending jobs. QuickJS is currently the reference
implementation. Duktape 2.7 does not expose a built-in Promise/job-queue API
in its public C interface. The adapter therefore uses a small synchronous
thenable fallback for `.then()`-based host APIs; it is not a standards-compliant
Promise or microtask queue. Synchronous entries remain independently usable.

---

## Supported Engines

| Engine | Language | Native API Model | Adapter | FetchContent Source |
| --- | --- | --- | --- | --- |
| **QuickJS** | C | Reference-counted handles | `engines/adapter_quickjs.c` | `bellard/quickjs` (Git) |
| **Hermes** | C++17 | JSI (`facebook::jsi`) | `engines/adapter_hermes.cpp` | `facebook/hermes` (Git) |
| **JerryScript** | C | Reference-counted values | `engines/adapter_jerryscript.c` | `jerryscript-project/jerryscript` (Git) |
| **Duktape** | C | Stack-based C API | `engines/adapter_duktape.c` | Official v2.7.0 release archive |
| **Moddable XS** | C | Host API and remembered slots | `engines/adapter_xs.c` | `Moddable-OpenSource/moddable` (Git) |
| **LibJS** | C++20 | SerenityOS VM and GC handles | `engines/adapter_libjs.cpp` | `SerenityOS/serenity` Lagom build |
| **Espruino** | C++17 adapter over C | Embedded interpreter and `JsVar` handles | `engines/adapter_espruino.cpp` | `espruino/Espruino` (`BOARD=EMBED`) |

All seven engines are independently built and tested in CI against the same shared demo, filesystem, and network plugins where the engine adapter exposes native callbacks. Espruino provides evaluation, scoped `JsVar` handles, object property access, native callback registration, and direct callback invocation through its adapter bridge.

---

## Core Architecture

* **Versioned C ABI & Forward Compatibility:** `japic_vtable_t`, `japic_env_t`, and `japic_plugin_t` carry `abi_version` and `struct_size` metadata. Safe dispatcher helpers (`japic_begin_scope()`, `japic_create_object()`, `japic_get_external()`, etc.) check `struct_size` and return `JAPIC_ERR_UNSUPPORTED` when called against older implementations.

### Primitive and asynchronous values

The public ABI provides engine-independent constructors for common JavaScript
values: `japic_create_boolean()`, `japic_create_number()`,
`japic_create_integer()`, and `japic_create_bytes()`. The byte constructor
represents a JavaScript `Uint8Array`. Promise construction is exposed through
`japic_create_promise()`, which returns handles for the promise, its resolve
function, and its reject function; `japic_promise_resolve()` and
`japic_promise_reject()` settle those functions with another value handle.

These functions use the same versioned VTable and handle-scope rules as the
existing constructors. An adapter that does not implement a newly added
operation returns `JAPIC_ERR_UNSUPPORTED`, preserving compatibility with
older engines and plugins. QuickJS currently provides the complete primitive,
`Uint8Array`, and Promise implementation.
* **Engine-Independent Handles & Scopes:** Engine values are abstracted as integer handle IDs (`japic_handle_t`) managed via `japic_begin_scope()` / `japic_end_scope()`, with length-delimited byte strings (`japic_bytes_t`). This keeps the ABI binary-safe for both `DIRECT` and `IPC_SANDBOX` execution.
* **External State & Lifecycle Management:** Native C structs can be bound to JavaScript objects with `japic_attach_external()` / `japic_get_external()`, running user-supplied finalizers on cleanup. Hosts validate plugins with `japic_plugin_validate()` and tear them down cleanly with `japic_plugin_shutdown()`.
* **Cross-Platform Dynamic Loader:** `include/japic_loader.h` wraps `LoadLibraryA` / `GetProcAddress` on Windows and `dlopen` / `dlsym` on POSIX to load shared plugins exporting `japic_plugin_entry`.
* **Default-Deny Permissions:** `japic_permissions_t` is a fixed-size, allocation-free ruleset attached to `japic_env_t`. OS plugins call `japic_env_check_fs()` (directory-boundary matching) and `japic_env_check_net()` (exact `host[:port]` matching). Calls are denied whenever no permission context is bound.

---

## Writing a Plugin or Host API Binding

A `japic` plugin—or a host application's scripting API module—depends solely on `japic.h` and exports a single entry point using `JAPIC_PLUGIN_EXPORT`:

```c
#include "japic.h"

static japic_status_t hello(japic_env_t *env, japic_handle_t this_value,
                            const japic_handle_t *argv, size_t argc,
                            japic_handle_t *result, void *user_data)
{
    static const uint8_t text[] = "ok";
    (void)this_value; (void)argv; (void)argc; (void)user_data;
    return japic_create_string(env, text, sizeof(text) - 1u, result);
}

static japic_status_t init_plugin(japic_env_t *env, japic_handle_t *exports)
{
    static const japic_property_def_t defs[] = {
        {"hello", sizeof("hello") - 1u, hello, NULL}
    };
    if (japic_create_object(env, exports) != JAPIC_OK) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    return japic_define_properties(env, *exports, defs, 1);
}

static const japic_plugin_t plugin = {
    JAPIC_ABI_VERSION,
    (uint32_t)sizeof(japic_plugin_t),
    "hello-plugin",
    sizeof("hello-plugin") - 1u,
    init_plugin,
    NULL
};

JAPIC_PLUGIN_EXPORT const japic_plugin_t *japic_plugin_entry(void)
{
    return &plugin;
}

```

---

## Requirements

* CMake 3.16 or newer
* A C99 compiler
* A C++17 compiler for the Hermes adapter
* Git and network access when using FetchContent dependencies

Duktape is fetched as a generated v2.7.0 release archive. A local Duktape source tree must already contain generated `duktape.c` and `duktape.h` files.

Moddable XS is built from the `xs/includes`, `xs/sources`, and platform files in
the Moddable repository. `JAPIC_FETCH_XS=ON` fetches that repository automatically;
alternatively, set `JAPIC_XS_SOURCE_DIR` to an existing checkout. Unix builds
require the `gio-2.0` development package.

LibJS is provided by SerenityOS and is built through its host-build system,
Lagom. `JAPIC_FETCH_LIBJS=ON` fetches the SerenityOS source tree; alternatively,
set `JAPIC_LIBJS_SOURCE_DIR` to an existing checkout. LibJS currently requires
CMake 3.21 or newer and a C++20-capable toolchain.

Espruino is generated from the official embedded target. It requires GNU Make,
Python 3, and a checkout containing the `BOARD=EMBED` generator.
`JAPIC_FETCH_ESPRUINO=ON` fetches the repository automatically; alternatively,
set `JAPIC_ESPRUINO_SOURCE_DIR` to an existing checkout. The generated
`espruino_embedded.c`, `espruino_embedded.h`, and `jstypes.h` files are build
artifacts and are not committed to the japic repository. When `BOARD=EMBED`
generation is unavailable in a restricted environment, set
`JAPIC_ESPRUINO_PREGENERATED_DIR` to an Espruino tree containing the generated
`bin/` and `gen/` artifacts; this skips the Make-based generation step while
leaving the normal generation path unchanged.

## Build and Test

The CMake integration can bundle a JavaScript engine into the build by enabling
the corresponding option. CMake fetches the engine source with `FetchContent`,
builds the adapter and `japic` runtime together, and exposes the resulting
engine-enabled target for straightforward application integration. This keeps
the application-side setup to a small set of CMake options while preserving
the common C ABI for plugins.

The execution backend is selected exclusively at configure time with
`JAPIC_BACKEND`. The default is `DIRECT`, which runs the engine and native
plugins in the application process:

```sh
cmake -S . -B build-quickjs \
  -DJAPIC_BACKEND=DIRECT \
  -DJAPIC_ENABLE_QUICKJS=ON \
  -DJAPIC_FETCH_QUICKJS=ON
```

Configuration errors are reported during the CMake configure step rather than
being silently ignored. In particular, each `JAPIC_BUNDLE_STD_*` switch
requires `JAPIC_BUNDLE_STD=ON`, and `JAPIC_IPC_ENABLE_TCP=ON` requires
`JAPIC_BACKEND=IPC_SANDBOX`. For example, these intentionally invalid
configurations fail immediately:

```sh
cmake -S . -B build-invalid-std \
  -DJAPIC_BUNDLE_STD=OFF \
  -DJAPIC_BUNDLE_STD_FS=ON

cmake -S . -B build-invalid-tcp \
  -DJAPIC_BACKEND=DIRECT \
  -DJAPIC_IPC_ENABLE_TCP=ON
```

`IPC_SANDBOX` and its optional TCP transport build the standalone IPC framing
layer (`japic_ipc`) and the engine-specific worker runtime. The host process
contains the IPC proxy, while the selected engine and native plugins are
loaded only by the worker process. This keeps `DIRECT` and `IPC_SANDBOX`
mutually exclusive at configure time.

The IPC layer also provides a platform-specific loopback transport: POSIX
uses `socketpair(AF_UNIX, SOCK_STREAM, 0, ...)`, while Windows uses a pair of
anonymous byte-stream pipes. Both expose the same `japic_ipc_io_t` callbacks,
allowing the RPC layer to remain independent of the operating system.

The initial RPC layer defines request/response flags and the `HELLO`, `PING`,
and `SHUTDOWN` control operations. `HELLO` uses fixed-size, little-endian
fields for ABI version, VTable size, and capability flags; incompatible
versions return `JAPIC_ERR_UNSUPPORTED` before engine calls are dispatched.

The `japic_ipc_worker` smoke worker and platform-specific process wrapper
exercise the complete control-plane lifecycle across a real process boundary:
the host listens and launches the worker, performs `HELLO` and `PING`, sends
`SHUTDOWN`, and waits for the worker's exit status.

For an IPC worker build, enable one engine and run the complete integration
suite as follows:

```sh
cmake -S . -B build-ipc-hermes \
  -DJAPIC_BACKEND=IPC_SANDBOX \
  -DJAPIC_ENABLE_HERMES=ON \
  -DJAPIC_FETCH_HERMES=ON \
  -DJAPIC_BUILD_EXAMPLES=ON
cmake --build build-ipc-hermes
ctest --test-dir build-ipc-hermes --tests-regex '^japic\.' --output-on-failure
```

The worker-specific CTest groups cover control-plane messages, EVAL,
shared-plugin loading, and filesystem/network permissions. The same tests are
registered for QuickJS, Hermes, JerryScript, Duktape, Moddable XS, LibJS, and Espruino (when the
required engine sources are available). The test implementations use the common IPC
backend API; their historical `test_ipc_quickjs_*` filenames do not imply a
QuickJS dependency.

For example, the following configuration bundles QuickJS:

```sh
cmake -S . -B build-quickjs \
  -DJAPIC_ENABLE_QUICKJS=ON \
  -DJAPIC_FETCH_QUICKJS=ON
cmake --build build-quickjs

```

Use the corresponding options to bundle Hermes, JerryScript, Duktape, Moddable XS, LibJS, or Espruino:

```sh
cmake -S . -B build-hermes \
  -DJAPIC_ENABLE_HERMES=ON \
  -DJAPIC_FETCH_HERMES=ON

cmake -S . -B build-jerryscript \
  -DJAPIC_ENABLE_JERRYSCRIPT=ON \
  -DJAPIC_FETCH_JERRYSCRIPT=ON

cmake -S . -B build-duktape \
  -DJAPIC_ENABLE_DUKTAPE=ON \
  -DJAPIC_FETCH_DUKTAPE=ON

cmake -S . -B build-xs \
  -DJAPIC_ENABLE_XS=ON \
  -DJAPIC_FETCH_XS=ON

cmake -S . -B build-libjs \
  -DJAPIC_ENABLE_LIBJS=ON \
  -DJAPIC_FETCH_LIBJS=ON

cmake -S . -B build-espruino \
  -DJAPIC_ENABLE_ESPRUINO=ON \
  -DJAPIC_FETCH_ESPRUINO=ON

```

Run the complete test suite for an engine-enabled build with:

```sh
ctest --test-dir build-quickjs --tests-regex '^japic\.' --output-on-failure
```

The example build produces `japic_demo_shared`, `japic_fs_shared`, and `japic_net_shared`. The same compiled plugin can be loaded by each supported engine.

The `japic_net_shared` example exposes `checkHost(host)` and verifies an exact network permission rule without opening a socket. This keeps permission evaluation separate from transport implementation and provides a safe foundation for future HTTP plugins.

## Security Notes

The `DIRECT` backend runs native plugins in-process and is intended for trusted code. The permission layer is not an operating-system sandbox by itself; untrusted plugins should run in a separate sandboxed process or a WASM runtime.

Filesystem permission checks are deny-by-default. The filesystem example normalizes paths, rejects parent-directory segments and embedded NUL bytes, and checks the normalized path before opening the file. Network rules use exact host and optional port matching.

## Continuous Integration

GitHub Actions runs a matrix for QuickJS, Hermes, JerryScript, Duktape, Moddable XS, LibJS, and Espruino in both `DIRECT` and `IPC_SANDBOX` modes. Each job fetches its engine dependency, performs a Release build, and runs the complete CTest suite, including control-plane, EVAL, shared-plugin, filesystem-permission, and network-permission tests where supported by the adapter.

## Known Limitations

* Duktape external-state cleanup is covered by a dedicated shutdown/GC smoke test; its engine-specific finalizer integration is still being refined.
* Espruino supports evaluation, basic values, object properties, handle scopes, native callback registration, and `CALL`. External values are not yet implemented by its adapter.
* FetchContent dependencies should be pinned to immutable commits or release archives for reproducible production builds.
* The public ABI is experimental and may change before a stable release.

The `WASM` backend remains a future extension built around the same integer
handle IDs, length-delimited byte strings, and versioned VTables.

