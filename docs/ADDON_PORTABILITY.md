# Shared Add-on Architecture for Nwras Applications

Status: architecture contract for the final integration stages. This document does not claim that dynamic add-on loading is implemented yet.

## Goal

Modeling systems created in **Nwras Imator Modeling App** must be reusable in the sibling **Nwras Animator** application as independently installable add-ons. The two applications remain separate products; reusable capabilities are extracted behind a shared SDK rather than copying the whole application.

## What should be reusable

- Mesh data, topology validation, mesh operators, and modifier evaluation.
- Modeling tools and their tool settings.
- Sculpt brushes and brush settings.
- Armature, rigging, and weight-painting systems.
- UV tools and material utilities.
- Import/export handlers and optional editor panels.

The host-specific viewport, window management, project browser, and application branding remain owned by each application.

## Target package layout

A distributable add-on will use a versioned package directory:

```text
example-tool.nwaddon/
  addon.json
  bin/                 # optional platform-specific module
  python/              # optional Python entry points
  resources/
  README.md
```

The manifest will declare a unique add-on id, display name, version, SDK/API version, supported host applications, entry point, and dependencies. Add-ons must not assume that the host is the modeling app.

## Shared SDK boundary

Create a shared `nwras-addon-sdk` during the final integration stage. It will expose a small, versioned host API for:

- Registering and unregistering tools, modifiers, panels, commands, and file handlers.
- Reading and writing documented scene/mesh data through host-owned interfaces.
- Receiving lifecycle notifications and reporting errors.
- Querying host capabilities and API versions.

Prefer a stable C-compatible plugin boundary for native modules so both applications can load the same binary only when platform and ABI compatibility match. Keep C++ implementation details behind the SDK. Python add-ons use the same conceptual registration API through a thin bridge.

## Portability rules from now on

1. Keep geometry algorithms separate from GLFW, OpenGL calls, and UI drawing.
2. Keep tool state and settings in explicit data structures; do not hide essential settings in global variables.
3. Give every system clear register/unregister and enable/disable behavior before it becomes an add-on.
4. Use host interfaces for selection, scene access, undo, notifications, and drawing; never reach directly into another application's globals.
5. Version serialized settings and modifier parameters.
6. Declare hardware requirements and provide a low-cost path for Intel HD-class integrated graphics.
7. A module must fail gracefully when a host capability is unavailable.
8. Add automated tests for reusable core algorithms independently of either application.

## Migration plan

- **Stage 6:** keep the modifier algorithms independent of viewport rendering and define serializable modifier identifiers/settings.
- **Stages 7–9:** build sculpt, rigging, UV, and material systems around the same host-neutral interfaces.
- **Stage 10:** extract shared geometry/tool code into the SDK; implement package manifests, discovery, enable/disable, dependency checks, and API compatibility checks in both applications; port selected systems into Nwras Animator as add-ons; test install, load, use, disable, and uninstall in both hosts.

## Compatibility and safety

An add-on is enabled only when its manifest and API version are compatible. Native modules are platform-specific and must be built for the target OS/architecture. Python add-ons are preferred for lightweight extensions where native performance is unnecessary. The host must show clear errors for missing dependencies or incompatible versions and must not load arbitrary packages silently.

## Current implementation status

The current modeling app has a monolithic native prototype. The modifier stack is an early system, not yet an independently loadable plugin. The SDK, package loader, Python bridge, shared library extraction, and Nwras Animator integration are planned final-stage deliverables. Do not describe them as complete until both applications pass integration tests.
