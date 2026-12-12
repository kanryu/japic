# japic

**JavaScript API for C** — an engine-agnostic, versioned C ABI for building portable JavaScript native plugins with a built-in default-deny permission model.

Write a native plugin once in pure C, compile it into a shared library (`.dll` / `.so` / `.dylib`), and load it dynamically across **QuickJS**, **Hermes**, **JerryScript**, and **Duktape** without rewriting engine bindings.

---

## Why japic?

In the embedded JavaScript ecosystem, every engine exposes a fundamentally different native API: reference-counted handles (QuickJS, JerryScript), C++ JSI objects (Hermes), or Lua-style stacks (Duktape). Switching engines as a project grows—or supporting multiple runtimes at once—typically requires rewriting native bindings from scratch.

`japic` solves this with two core ideas:

1. **Write Once, Run Across Engines:** Plugins depend only on `include/japic.h`. Engine-specific adapters bridge each runtime's native API to a single stable C VTable.
2. **Security-First by Default:** Unlike host APIs that assume fully trusted local execution, `japic` embeds a **default-deny permission context** (`japic_permissions_t`) directly into the runtime environment so host-provided OS plugins can enforce filesystem and network boundaries consistently across engines.

---

## Supported Engines

| Engine | Language | Native API Model | Adapter | FetchContent Source |
| :--- | :--- | :--- | :--- | :--- |
| **QuickJS** | C | Reference-counted handles | `engines/adapter_quickjs.c` | `bellard/quickjs` (Git) |
| **Hermes** | C++17 | JSI (`facebook::jsi`) | `engines/adapter_hermes.cpp` | `facebook/hermes` (Git) |
| **JerryScript** | C | Reference-counted values | `engines/adapter_jerryscript.c` | `jerryscript-project/jerryscript` (Git) |
| **Duktape** | C | Stack-based C API | `engines/adapter_duktape.c` | Official v2.7.0 release archive |

All four engines are independently built and tested in CI against the same shared demo and filesystem plugins.

---

## Core Architecture

* **Versioned C ABI & Forward Compatibility:** `japic_vtable_t`, `japic_env_t`, and `japic_plugin_t` carry `abi_version` and `struct_size` metadata. Safe dispatcher helpers (`japic_begin_scope()`, `japic_create_object()`, `japic_get_external()`, etc.) check `struct_size` and return `JAPIC_ERR_UNSUPPORTED` when called against older implementations.
* **Engine-Independent Handles & Scopes:** Engine values are abstracted as integer handle IDs (`japic_handle_t`) managed via `japic_begin_scope()` / `japic_end_scope()`, with length-delimited byte strings (`japic_bytes_t`). This keeps the ABI binary-safe and prepares the ground for future `IPC_SANDBOX` and `WASM` backends.
* **External State & Lifecycle Management:** Native C structs can be bound to JavaScript objects with `japic_attach_external()` / `japic_get_external()`, running user-supplied finalizers on cleanup. Hosts validate plugins with `japic_plugin_validate()` and tear them down cleanly with `japic_plugin_shutdown()`.
* **Cross-Platform Dynamic Loader:** `include/japic_loader.h` wraps `LoadLibraryA` / `GetProcAddress` on Windows and `dlopen` / `dlsym` on POSIX to load shared plugins exporting `japic_plugin_entry`.
* **Default-Deny Permissions:** `japic_permissions_t` is a fixed-size, allocation-free ruleset attached to `japic_env_t`. OS plugins call `japic_env_check_fs()` (directory-boundary matching) and `japic_env_check_net()` (exact `host[:port]` matching). Calls are denied whenever no permission context is bound.

---

## Writing a Plugin

A `japic` plugin depends solely on `japic.h` and exports a single entry point using `JAPIC_PLUGIN_EXPORT`:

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