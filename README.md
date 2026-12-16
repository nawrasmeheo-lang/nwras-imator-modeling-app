# Nwras Imator Modeling App

A lightweight native 3D modeling application foundation designed to run on modest hardware.

## Current features
- Native C++17 application using GLFW and the OpenGL 2.1 compatibility renderer.
- Interactive 3D viewport with grid, XYZ axes, orbit camera, and zoom.
- Primitive mesh creation: Cube, UV Sphere, Cylinder, and Plane.
- Basic object management: select next/previous object, duplicate, and delete.
- Selected objects are highlighted; the window title shows the object count and selected object.
- No browser, Electron, or WebGL runtime.

## Viewport controls
- **Left mouse drag:** orbit the view.
- **Mouse wheel:** zoom.
- **R:** reset the view.
- **1 / 2 / 3 / 4:** add Cube / Sphere / Cylinder / Plane.
- **Tab:** select next object.
- **Shift + Tab:** select previous object.
- **Ctrl + D:** duplicate the selected object.
- **Delete / Backspace:** delete the selected object.
- **Esc:** exit.

The object list is also printed to the application console whenever it changes.

## Hardware target
The viewport intentionally uses a conservative OpenGL compatibility path suitable for older integrated graphics such as Intel HD Graphics 4000. Actual driver support varies by operating system.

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
