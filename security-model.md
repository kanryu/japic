# japic Security Model

This document describes the security properties and trust assumptions of
`japic` in both execution modes:

* `DIRECT`, where the JavaScript engine and native plugins run in the host
  process; and
* `IPC_SANDBOX`, where the JavaScript engine and plugins run in a separate
  worker process and communicate with the host through a framed RPC channel.

`japic` is a plugin and embedding framework. It provides permission checks,
ABI validation, handle management, and a process-separated execution path, but
it does not by itself turn arbitrary native code into a fully secure sandbox.
Production deployments should combine `japic` with operating-system process
restrictions, authenticated local endpoints where required, resource limits,
and a carefully controlled plugin supply chain.

## Security goals

The security design has the following goals:

1. Make access to host-provided filesystem and network functionality explicit
   and deny it when no permission context is present.
2. Keep engine-specific values behind opaque `japic_handle_t` identifiers and
   avoid exposing engine pointers through the common C ABI.
3. Validate ABI versions, structure sizes, frame boundaries, lengths, flags,
   and request correlation IDs before dispatching operations.
4. Allow an application to move untrusted or less-trusted plugins out of the
   host process without changing the plugin's source-level C ABI.
5. Ensure that plugin shutdown happens before the shared library is unloaded
   and before the worker's JavaScript runtime is destroyed.

The design does not claim that a native plugin is memory-safe. A plugin loaded
into a process can still exploit a memory-safety bug in that process. Process
separation reduces the blast radius, but it must be combined with OS-level
isolation to provide a strong sandbox.

## Trust model

The application host is trusted to configure the runtime, select plugins,
create permission rules, and manage the worker process. A plugin is not
automatically trusted merely because it implements the `japic` ABI.

In `DIRECT` mode, the host, JavaScript engine, adapter, and plugin share one
address space. Native code can read or modify process memory, call arbitrary
library functions, create threads, access files directly, or open sockets
without going through `japic`. Consequently, `DIRECT` should be used for
trusted plugins and embedded application code.

In `IPC_SANDBOX` mode, the host and worker have separate address spaces. The
worker contains the JavaScript engine, engine adapter, and dynamically loaded
plugin. The host retains the permission policy and communicates with the worker
using serialized messages. A worker compromise should not directly overwrite
host memory, although it can still attack the worker's OS account, consume
resources, exploit transport or parser bugs, or abuse any capabilities granted
to the worker by the operating system.

## DIRECT mode

### Execution boundary

The `DIRECT` backend connects the common VTable directly to the selected engine
adapter. A call to `japic_create_object()`, `japic_call()`, or
`japic_define_properties()` becomes an in-process adapter call. This provides
low overhead and is suitable for embedded systems and trusted extensions.

The boundary is an ABI boundary, not a security boundary. The following are
inside the same trust domain:

* the application;
* the JavaScript engine and its garbage collector;
* the `japic` adapter and backend;
* statically linked plugins; and
* shared libraries loaded with `LoadLibraryA` or `dlopen`.

An attacker who can replace a plugin file, influence the plugin search path,
or execute JavaScript that reaches an unsafe native binding may gain the same
privileges as the host process.

### Permission context

`japic_permissions_t` is a fixed-size, allocation-free ruleset. It contains
filesystem roots and exact network host rules. A permission context is attached
to `japic_env_t`, and OS-facing plugins call:

```c
japic_env_check_fs(env, absolute_path);
japic_env_check_net(env, host_and_optional_port);
```

The checks are default-deny: a missing permission context or a rule mismatch
returns `JAPIC_ERR_PERMISSION_DENIED`.

Filesystem rules use directory-boundary matching. A rule for `/data/app` does
not grant `/data/application`. The example filesystem plugin additionally:

* rejects embedded NUL bytes;
* rejects `..` path segments;
* creates a temporary NUL-terminated copy only after validating the byte range;
* canonicalizes the path; and
* checks the canonical path before opening the file.

Network rules are exact `host[:port]` matches. The example network plugin only
checks policy and does not open a socket, which keeps permission tests
deterministic and independent of external network availability.

These checks protect code that uses the `japic` OS-plugin contract. They cannot
prevent a native plugin from calling `open()`, `CreateFileA()`, `connect()`, or
an equivalent OS API directly. That is one of the reasons untrusted native
plugins should not be run in `DIRECT` mode.

### ABI and lifetime protections

The common ABI carries `abi_version` and `struct_size` in VTables, environments,
and plugin descriptors. Safe dispatch helpers verify that a field is present
before calling it. Unsupported fields return `JAPIC_ERR_UNSUPPORTED` instead of
dereferencing a missing function pointer.

Engine values are represented by opaque integer handles. Handle scopes provide a
bounded lifetime for temporary values created during a native callback. External
state is attached to JavaScript objects through adapter-specific lifetime
management and is released through the registered finalizer.

These mechanisms reduce accidental misuse between the plugin and the adapter;
they are not substitutes for memory-safe native code or compiler hardening.

### Dynamic plugin loading

The loader validates the exported `japic_plugin_entry` result before use. A
successful load is followed by plugin initialization. On shutdown, the host
must call the plugin's shutdown callback before unloading the shared library.
Loading a library from an untrusted or attacker-controlled directory is unsafe;
applications should use an allowlisted plugin directory, verify signatures or
hashes, and avoid search-path ambiguity.

## IPC_SANDBOX mode

### Process topology

The process-separated topology is:

```text
+-----------------------------+       framed RPC       +-----------------------------+
| Host process                | <--------------------> | Worker process              |
|                             |                        |                             |
| application                |                        | JavaScript engine           |
| permission policy          |                        | engine adapter              |
| IPC proxy VTable            |                        | native shared plugins       |
| OS policy / lifecycle      |                        | worker-local handles        |
+-----------------------------+                        +-----------------------------+
```

The current QuickJS worker is started as a separate process. The host performs
the control-plane handshake, configures permissions, loads a plugin in the
worker, and waits for the worker's exit status. The worker does not receive
host pointers through the common ABI.

`japic_ipc_init_with_permissions()` serializes the permission rules and sends
them through `JAPIC_IPC_OP_SET_PERMISSIONS`. The worker decodes into a local
temporary ruleset and atomically replaces its active rules only after the full
payload has passed validation. This prevents a malformed replacement from
clearing an already active policy.

### Transport and endpoint assumptions

The transport abstraction supports platform-specific byte streams:

* POSIX Unix-domain sockets;
* Windows named pipes; and
* optional loopback TCP when `JAPIC_IPC_HAS_TCP` is enabled.

The stream is framed, so transport read boundaries do not define message
boundaries. POSIX writes retry `EINTR` and use `MSG_NOSIGNAL` where available;
Windows handles are closed carefully when one named-pipe handle is used for
both reading and writing.

The default local transports provide locality, not authentication. A hostile
process that can connect to or interfere with the endpoint may be able to send
RPC messages. Applications should create endpoints in a protected directory,
use unpredictable endpoint names, restrict filesystem permissions, and avoid
exposing TCP transports outside loopback. If TCP is used across trust domains,
an authenticated and encrypted channel must be added; the current protocol is
not TLS and does not authenticate peers.

### Handshake and protocol validation

The host and worker begin with `HELLO`. The request and response contain the
ABI version, VTable size, capabilities, and request ID. A mismatch is rejected
with `JAPIC_ERR_UNSUPPORTED` before plugin operations are accepted.

Every RPC frame has a fixed little-endian header containing:

* payload size;
* protocol version;
* opcode;
* flags;
* reserved bits; and
* request ID.

The decoder checks payload limits, response/request flags, expected opcodes,
request IDs, fixed response sizes, and reader offsets. Length-prefixed strings
and byte arrays are validated before allocation or copying. In particular:

* plugin paths are copied into a new NUL-terminated buffer only after embedded
  NUL bytes are rejected;
* `argc` is checked against the remaining payload before allocating an argument
  array;
* evaluation scripts are copied and explicitly NUL-terminated before being
  passed to `JS_Eval()`; and
* trailing bytes are rejected for operations that define an exact payload.

Unknown operations and malformed frames fail closed rather than being silently
ignored.

### Handle and callback isolation

`japic_handle_t` values cross the IPC boundary as integer IDs. Engine pointers,
QuickJS values, and host addresses are never serialized as raw pointers.
Worker-side handle tables remain inside the worker process.

Property definitions use callback IDs. When JavaScript invokes a host callback,
the worker sends `JAPIC_IPC_OP_INVOKE_CALLBACK` with the callback ID, `this`
handle, and argument handles. The host looks up the ID in its callback table,
executes the callback, and returns a status plus result handle.

The response wait loop is re-entrant: while waiting for a response, the host
can dispatch an incoming callback request; while the worker waits for a host
callback response, it can dispatch nested worker requests. This enables a
callback to call `japic_create_string()` or other supported operations without
passing function pointers across the process boundary.

Re-entrancy increases complexity. Implementations must keep request IDs unique,
bound callback table growth, validate every nested frame, and avoid unbounded
recursive calls. Applications should also impose callback and evaluation time
limits when running untrusted scripts.

### Plugin lifecycle

`JAPIC_IPC_OP_LOAD_PLUGIN` sends a length-delimited path to the worker. The
worker:

1. rejects malformed or embedded-NUL paths;
2. loads and validates the shared library;
3. initializes the plugin against the worker's `japic_env_t`;
4. returns the exports handle; and
5. retains the plugin handle for the worker lifetime.

At shutdown, the worker releases open scopes, calls each plugin's shutdown
callback in reverse load order, unloads each shared library, releases callback
references, and only then destroys the QuickJS runtime. This ordering prevents
plugin code or finalizers from running after the library containing them has
been unloaded.

The plugin path is a capability. It must not be accepted from an untrusted
caller without host-side allowlisting, canonicalization, and integrity checks.
The worker's ability to load arbitrary paths should also be restricted by its
working directory, OS account, and process sandbox.

### Resource exhaustion and worker failure

The host detects transport failure and non-zero worker exit status. A worker
crash does not directly corrupt host memory, but it can still cause service
denial. The host should enforce:

* maximum frame and script sizes;
* maximum number of loaded plugins and callbacks;
* evaluation and RPC timeouts;
* worker memory and CPU limits; and
* a restart or quarantine policy after repeated failures.

The process wait API supports bounded waiting. A timeout must be treated as a
security-relevant failure, followed by a controlled worker termination and
resource cleanup rather than an indefinite blocking wait.

## Operating-system sandboxing

`IPC_SANDBOX` separates address spaces, but the current framework does not
automatically install every OS restriction. A production host should apply
platform controls before loading untrusted plugins, for example:

* Linux: a dedicated UID, chroot or mount namespace where appropriate,
  Landlock filesystem rules, seccomp filters, cgroup limits, and a private
  network namespace;
* macOS: a dedicated account, sandbox profile, filesystem restrictions, and
  resource limits; and
* Windows: a restricted token, Job Object limits, protected working
  directories, and carefully scoped named-pipe ACLs.

The worker should receive only the files, directories, inherited handles, and
environment variables it actually needs. Do not pass sensitive environment
variables, broad inherited descriptors, or host secrets to an untrusted worker.

## Deployment checklist

Before deploying a plugin-enabled application:

1. Use `DIRECT` only for trusted native code.
2. Use `IPC_SANDBOX` for plugins that are less trusted, and apply OS-level
   restrictions to the worker.
3. Pin fetched engine sources and verify plugin signatures or hashes.
4. Keep plugin directories and IPC endpoint directories non-writable by
   untrusted users.
5. Configure explicit filesystem and network allowlists; rely on default deny.
6. Reject embedded NUL bytes and non-canonical paths at every native boundary.
7. Set RPC, evaluation, memory, CPU, and plugin-count limits.
8. Treat worker crashes, protocol errors, and timeouts as failures.
9. Keep the host and worker protocol versions synchronized and reject unknown
   versions or flags.
10. Log plugin identity, permission configuration, worker lifecycle events, and
    denied operations without logging secrets or file contents.

## Security status

The repository currently demonstrates:

* default-deny filesystem and exact-match network permission checks;
* shared-plugin loading in a separate QuickJS worker;
* permission transfer through `SET_PERMISSIONS`;
* framed, length-checked RPC with ABI handshake;
* re-entrant host callbacks; and
* orderly plugin shutdown and unload.

These features establish the security-oriented foundation of `japic`. They do
not replace an OS sandbox, cryptographic plugin verification, authenticated
remote transport, or a security audit of the JavaScript engines and native
plugins themselves.
