# Nwras Imator Modeling App

A lightweight native 3D modeling application foundation designed for modest hardware.

## Current features
- Native C++17 application with GLFW and OpenGL 2.1 compatibility rendering.
- 3D viewport with grid, XYZ axes, orbit camera, and zoom.
- Primitive creation: Cube, UV Sphere, Cylinder, and Plane.
- Visible Outliner panel listing scene objects; click a row to select it.
- Click near a mesh in the viewport to select it; selected objects are highlighted.
- Duplicate and delete objects; selection can also be changed from the keyboard.
- No browser, Electron, or WebGL runtime.

## Controls
- **Left mouse drag:** orbit the view.
- **Left click on an object:** select the nearest object.
- **Left click in the Outliner:** select that object.
- **Mouse wheel:** zoom.
- **R:** reset view.
- **1 / 2 / 3 / 4:** add Cube / Sphere / Cylinder / Plane.
- **Tab / Shift + Tab:** next / previous object.
- **Ctrl + D:** duplicate selected object.
- **Delete / Backspace:** delete selected object.
- **Esc:** exit.

## Hardware target
The viewport uses a conservative OpenGL compatibility path intended for older integrated graphics such as Intel HD Graphics 4000. Actual driver support varies by operating system.

## Build
Requirements: CMake 3.20+, a C++17 compiler, OpenGL development headers, and internet access on the first configure (CMake downloads GLFW).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

On Debian/Ubuntu:
```sh
sudo apt install build-essential cmake libgl1-mesa-dev xorg-dev
```

## Architecture
C++ owns geometry, viewport rendering, and performance-critical modeling operations. Python is planned as an optional scripting/tool layer.
