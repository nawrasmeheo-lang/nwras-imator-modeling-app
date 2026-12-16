# Nwras Imator Modeling App

A lightweight native 3D modeling application foundation designed to run on modest hardware.

## Current foundation
- Native C++17 application.
- GLFW window and OpenGL 2.1 compatibility rendering path.
- Interactive 3D viewport with grid, XYZ axes, and a starter cube.
- Orbit with left mouse drag, zoom with the scroll wheel, reset view with **R**, exit with **Esc**.
- No browser, Electron, or WebGL runtime.

## Hardware target
The first viewport intentionally uses a conservative OpenGL compatibility path suitable for older integrated graphics such as Intel HD Graphics 4000. Actual driver support varies by operating system.

## Build
Requirements: CMake 3.20+, a C++17 compiler, OpenGL development headers, and internet access on the first configure (CMake downloads GLFW).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

On Debian/Ubuntu, install prerequisites with:
```sh
sudo apt install build-essential cmake libgl1-mesa-dev xorg-dev
```

## Planned architecture
C++ owns geometry, viewport rendering, and performance-critical modeling operations. Python will be added as an optional scripting/tool layer after the native viewport foundation is stable.
