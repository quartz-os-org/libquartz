# libquartz

libquartz is the app-facing C library for quartz OS services. It exposes
opaque references and calls for service management, notifications, file
selection, and other desktop and system facilities.

An app calls libquartz to start or inspect a service it has permission to
control. The implementation behind that interface talks to the selected
init or supervisor. A notification follows the same pattern through the
selected desktop provider.

[mica](https://github.com/quartz-os-org/quartz-libc) is the separate C
library and runtime. [quartz-core](https://github.com/quartz-os-org/quartz-core)
owns services and provider adapters. The public compatibility contract
and cross-release conformance tests live in
[quartz-contract](https://github.com/quartz-os-org/quartz-contract).

The first prototype in `quartz.h` and `quartz.c` opens a local client,
starts or stops the example service, and reads its state and retry count.
The VM smoke client links this code statically and exercises transport and
service behavior. The published shared-library ABI and opaque service
references remain part of the design.

The initial session interface supplies the interactive shell, monospace font,
and proxy environment values. Build the versioned shared library with
`make` and run `make check` for the session API tests. The reference provider
reads the shell from the account database and reads the font and proxy
settings from the session environment. Console links to this library on the
base side. Its compatibility patch and private dependencies live with its
quartz-system recipe.

Desktop adapters enumerate installed gems with `quartz_gem_foreach` and
can watch for changes with `quartz_gem_watch_open`. The caller supplies the
presentation. `gem` owns the per-user registry and atomically replaces the
snapshot. Registration preserves application identity and location.
## Boot logs

`quartz_log_open_boot` requests the current or previous boot log from
quartz-core. The caller closes the read-only descriptor. The reference
service currently allows UID 0. `quartz-logs [--previous]` uses this API.

## Service readiness

A service launched by garnet with `ready notify` calls `quartz_service_ready`
once after startup. The call uses the descriptor assigned at launch and does
not connect to a privileged service or accept a service ID from the caller.

## Contributing

Read the [contribution guidelines](CONTRIBUTING.md) before proposing a change.

## License

Original quartz code and documentation in this repository are available under the [MIT License](LICENSE). Third-party material and upstream-derived patches remain subject to their applicable licenses and notices.
