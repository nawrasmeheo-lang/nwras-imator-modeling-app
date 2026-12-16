# Nwras Imator Modeling App

A lightweight native 3D modeling application designed for modest hardware.

## Current features
- Native C++17 application using GLFW and OpenGL 2.1 compatibility rendering.
- 3D viewport with grid, XYZ axes, orbit camera, and zoom.
- Primitive creation: Cube, UV Sphere, Cylinder, and Plane.
- Visible Outliner panel; click an entry to select an object.
- Click near an object in the viewport to select it.
- Move, rotate, and uniform scale tools with on-screen gizmos.
- Duplicate and delete objects.
- No browser, Electron, or WebGL runtime.

## Controls
- **Left mouse drag on empty viewport:** orbit the view.
- **Left click on an object:** select it.
- **Left click in the Outliner:** select that object.
- **Drag a gizmo handle:** transform the selected object.
- **G:** Move tool.
- **R:** Rotate tool.
- **S:** Scale tool.
- **Mouse wheel:** zoom.
- **Home:** reset view.
- **1 / 2 / 3 / 4:** add Cube / Sphere / Cylinder / Plane.
- **Tab:** enter or leave the initial Edit Mode.
- **Shift + Tab:** previous object while in Object Mode.
- **V / E / F:** choose Vertex / Edge / Face selection mode while in Edit Mode.
- **Shift + E:** extrude the selected face (Face mode).
- **I:** inset the selected face (Face mode).
- **J:** merge the selected vertex into its nearest neighbour (Vertex mode).
- **K:** fill a closed boundary loop from a selected boundary edge (Edge mode).
- **Ctrl + D:** duplicate selected object.
- **Delete / Backspace:** delete selected object.
- **Esc:** exit.

The Move gizmo provides screen-oriented X/Y/Z handles. Rotate currently rotates around the object's Y axis; Scale is uniform. Transforming is performed by dragging the corresponding on-screen handle.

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


### Mirror
- Press `M` to toggle a live, non-destructive mirror across the object's local X axis.
- The mirrored half follows the object's transforms and is included in the selection outline.


### Edit Mode component selection

Press `Tab` to enter Edit Mode. The three visible buttons on the left edge of the viewport switch between `VERTEX`, `EDGE`, and `FACE`; the active mode is highlighted. Click a visible mesh component to select it: vertices are shown as cyan points, edges as cyan lines, and the selected component is highlighted in gold. Face selection now groups adjacent coplanar triangles into a polygon where a shared triangulation edge can be identified, and the selected polygon is highlighted as a whole. This is a reconstruction from the current triangle buffer, not yet a persistent editable polygon mesh; some generated surfaces (especially curved or fan-triangulated regions) remain represented as multiple smaller faces. Keyboard shortcuts `V`, `E`, and `F` remain available. Initial topology operations are available: `Shift + E` extrudes the selected face along its normal, `I` insets the selected face, `J` merges the selected vertex into its nearest vertex, and `K` fills a closed boundary loop when an edge on that loop is selected. These operations rebuild the triangle render buffer from reconstructed polygons; the mesh is not yet stored as a persistent editable polygon data structure, and the merge target is automatically the nearest vertex.
