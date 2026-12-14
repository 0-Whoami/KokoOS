# Diagram inventory

| Name | Purpose | Source depicted | Chapter |
| --- | --- | --- | --- |
| `three-layer-boundary.svg` | Show the boundaries between [app](../glossary.md#app), system, and [kernel](../glossary.md#kernel) layers. | `docs/internals/Architecture.md`, section 1 | `docs/internals/Architecture.md` |
| `boot-flow.svg` | Show the [architecture](../glossary.md#architecture) chapter's boot sequence. | `docs/internals/Architecture.md` | `docs/internals/Architecture.md` |
| `static-memory-layout.svg` | Show the static memory regions used by the system. | `docs/internals/Architecture.md`, section 2 | `docs/internals/Architecture.md` |
| `app-section-packing.svg` | Show how [app](../glossary.md#app) sections are packed. | `docs/guide/App-Development.md` | `docs/guide/App-Development.md` |
| `device-io-flow.svg` | Trace an application I/O call through descriptor resolution to a device callback. | `fs/file.c`, `usr/include/sys/device.h` | `docs/reference/OS-API-Reference.md` |
| `kernel-task-lifecycle.svg` | Show the [kernel](../glossary.md#kernel) [task](../glossary.md#task) lifecycle. | `kernel/docs/scheduler-and-sync.md` | `kernel/docs/scheduler-and-sync.md` |
| `scheduler-operation.svg` | Show the scheduler's tick, ready-queue, preemption, and switch decisions. | `kernel/src/sched.c` | `kernel/docs/scheduler-and-sync.md` |
