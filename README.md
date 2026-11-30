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

The public headers and implementation are pending.
