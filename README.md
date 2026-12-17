# Nwras Imator Modeling App

A lightweight native 3D modeling application designed for modest hardware.

## Current features

- Native C++17 application using GLFW and an OpenGL 3.3 compatibility-profile context. Mesh surfaces now use a GLSL 3.30 shader with VAO/VBO streaming; legacy fixed-function drawing remains temporarily for grid, wireframe, gizmos, and UI overlays during the staged migration.
- 3D viewport with grid, XYZ axes, orbit camera, zoom, and reset view.
- Primitive creation: Cube, UV Sphere, Cylinder, and Plane.
- Outliner panel and object selection.
- Move, rotate, and uniform scale tools with on-screen gizmos.
- Object duplication, deletion, and local-X mirror display.
- Edit Mode with persistent in-memory polygon topology and Vertex / Edge / Face selection.
- Mesh editing: Extrude, Inset, Merge-to-nearest, Fill boundary, Subdivide, Loop Cut, Bevel, Knife, and Bridge.
- No browser, Electron, or WebGL runtime.

## Windows 10/11 x64 test build

A dedicated GitHub Actions workflow builds a 64-bit Windows Release executable with MSVC and packages it as `Nwras-Imator-Modeling-App-Windows-x64.zip`. The build statically links the MSVC runtime so the test package does not depend on a separately installed Visual C++ runtime.

To download it:
1. Open the repository's **Actions** tab.
2. Select **Windows 10 x64 build** and open the latest successful run for the `modifier-stack` branch.
3. Under **Artifacts**, download `Nwras-Imator-Modeling-App-Windows-x64`.
4. Extract the ZIP and run `nwras-imator.exe` on a 64-bit Windows 10/11 PC.

The workflow runs the built-in topology and sculpt self-tests before uploading the package. The artifact is an unsigned test build, not an installer; Windows SmartScreen may show an unsigned-app warning. The artifact is retained for 30 days.

## Controls

### Object Mode
- **Left mouse drag on empty viewport:** orbit the view.
- **Left click on an object / Outliner row:** select it.
- **Drag a gizmo handle:** transform the selected object.
- **G / R / S:** choose the Move / Rotate / Scale gizmo (the current transform interaction is still gizmo-drag based, not Blender's full mouse-modal transform).
- **Shift + D:** duplicate the selected object.
- **X:** delete the selected object (Delete / Backspace remain aliases).
- **Shift + 1 / 2 / 3 / 4:** add Cube / Sphere / Cylinder / Plane.
- **Shift + M:** toggle local-X mirror display (application-specific shortcut).
- **Mouse wheel:** zoom.
- **Home:** reset view.
- **Tab:** enter or leave Edit Mode.

### Edit Mode
- **1 / 2 / 3:** Vertex / Edge / Face selection mode.
- **E:** extrude the selected face.
- **I:** inset the selected face.
- **M:** merge the selected vertex into its nearest vertex.
- **F:** fill a boundary loop from a selected boundary edge.
- **U:** subdivide the selected face; shared edge midpoints are propagated to adjacent faces.
- **Ctrl + R:** start Loop Cut on a selected edge; mouse wheel changes cut count, Enter applies, Esc cancels.
- **Ctrl + B:** start Bevel on a selected interior edge; mouse wheel changes segment count, Enter applies, Esc cancels.
- **K:** start Knife on a selected face; drag from one boundary edge to another to make a straight cut.
- **H:** bridge the two closed boundary loops in the selected object.
- **Esc:** cancel an active modal tool.

These are Blender-inspired bindings for the operations currently implemented. Full Blender parity is not claimed; for example, modal G/R/S transforms, multi-component selection, selection-all/deselect, and Undo/Redo still need implementation.

## Viewport and transform correctness updates

- Selected-object wireframes are drawn from polygon topology rather than every render-triangle edge, so quad triangulation diagonals are not presented as real mesh edges.
- Edit Mode vertices, edges, and selected-face overlays are rendered in the 3D camera/depth space. Hidden rear-side components are no longer intentionally drawn through the front surface.
- Transform gizmo axis handles are projected from the actual world X/Y/Z directions into the current camera view. Dragging an axis handle moves along that world axis instead of using unrelated fixed screen-pixel offsets.

These changes improve the viewport and gizmo behavior but do not yet provide Blender's full modal G/R/S transform workflow, snapping, pivot controls, or local-orientation modes.

## Modeling tool constraints

- Loop Cut follows quad strips and currently rejects unsupported non-quad edge flow.
- Bevel currently uses a fixed width and supports an edge shared by exactly two faces; segment count is adjustable.
- Knife creates a straight cut between two boundary points (not a freehand curved cut).
- Bridge requires exactly two closed boundary loops; it can connect loops with different vertex counts.
- Merge currently targets the nearest vertex automatically.
- The current topology is kept in memory; project save/load and interchange formats are planned for a later stage.

These are explicit current limits, not claims of full parity with Blender or other mature modeling tools.

## Workspace UI layout inventory

The workspace shell is organized before implementing the tools behind it:

- **Object Mode:** selection and transform tool shelf; transform panel; modifier, material, texture, and world sections.
- **Edit Mode:** vertex / edge / face selection controls; mesh statistics and mesh-edit tool shelf; mesh-data and selection sections.
- **Sculpt Mode:** sculpt-only tool shelf; brush radius, strength, falloff, normal radius, auto-smooth and symmetry settings; brush-library, brush-texture, stroke and falloff sections.
- **Weight Paint:** weight-paint tool shelf; radius, strength, weight, blend mode and vertex-group settings; vertex-groups and weight-tool sections.
- **Texture Paint:** texture-paint tool shelf; radius, strength, color, blend mode and active-image settings; image-slots, UV-map and stencil sections.
- **Vertex Paint:** vertex-paint tool shelf; radius, strength, color, blend mode and color-attribute settings; color-attribute, color-layer and palette sections.

The mode dropdown remains compact. Contextual controls and panels are shown for the selected mode rather than exposing every mode's tools at once. These sections are currently UI scaffolding and labels, not implemented painting/sculpting engines or fully interactive property widgets.

### Sculpt brushes (initial implementation)

The Sculpt Mode tool shelf contains Draw, Smooth, Grab, and Inflate. **Grab** and **Inflate** now deform the selected object's editable control mesh while dragging in the viewport:
- **Grab:** moves nearby control vertices in the camera's screen plane using a smooth radial falloff.
- **Draw:** raises nearby control vertices along their averaged vertex normals.
- **Smooth:** relaxes nearby control vertices toward the average positions of their connected neighbors, using a snapshot per stroke sample to avoid order-dependent smoothing.
- **Inflate:** moves nearby control vertices along their averaged vertex normals.
- **Mouse wheel over the viewport:** changes brush radius (8–240 px).
- **[ / ]:** decrease / increase radius.
- **, / .:** decrease / increase strength (0.05–1.0).

The brush cursor displays the current radius. Deformation is stored in the control mesh and therefore passes through the existing modifier evaluation stack. The current implementation is vertex-based and screen-space weighted; it does not yet perform occlusion-aware surface picking, dynamic topology, symmetry sculpting, undo strokes, or true surface-continuous brush sampling. Draw and Smooth now perform basic control-mesh deformation. All four brushes use the same smooth radial falloff and radius/strength controls.

## Workspace modes (Stage 7 foundation)

The viewport header now uses a compact Blender-style mode dropdown instead of a row of permanent mode buttons. The selector includes:

- Object Mode
- Edit Mode
- Sculpt Mode
- Weight Paint
- Texture Paint
- Vertex Paint

The left tool shelf changes its icon set according to the active mode; Vertex / Edge / Face selection controls appear only in Edit Mode. The Tab shortcut continues to switch between Object and Edit Mode.

This is the workspace foundation for the remaining modes. Grab and Inflate now perform basic control-mesh sculpt deformation; Draw, Smooth, weight assignment, texture painting, and vertex-color painting are not yet implemented. Object Mode and Edit Mode retain their existing modeling behavior.

## Solid and Studio viewport shading (Stage 2 foundation)

The GLSL 3.30 mesh-surface pass now builds a per-triangle normal stream and supports three shader shading modes: unlit Solid (mode 0), directional Studio lighting (mode 1, currently the viewport default), and a procedural normal-based MatCap-style response (mode 2). Studio mode combines a key light, fill light, restrained specular response, and rim lift. Back-facing fragments invert their normal for two-sided surface readability; this does not enable global face culling, so open and double-sided modeling surfaces remain visible.

The renderer uploads interleaved position/normal data to its VAO/VBO and releases its GPU buffer, vertex array, and shader program during shutdown. The current lighting is a lightweight fixed studio rig, not a scene-light system; image-based MatCap assets, user-adjustable studio environments, material preview, and full backface-culling controls remain future work. This pass is still under CI validation and has not been visually tested on the target Intel HD 4000 machine.

## Viewport object picking

Edit Mode component picking now uses camera-depth ordering when projected vertices, edges, or faces overlap, so a front-facing component wins instead of an arbitrary rear-side candidate. Vertex and edge selection still use screen-space hit tolerances; this remains a CPU picker and has not yet been visually validated on the target machine.



Object Mode viewport selection now tests the projected triangles of evaluated mesh surfaces instead of selecting whichever object origin is nearest to the cursor. The hit test considers the frontmost triangle in camera depth, includes object transforms and the X Mirror display pass, and clears the active object when the user clicks empty viewport space. Outliner row selection remains available.

This is a CPU screen-space triangle hit test; it is not yet a full GPU ID-buffer picker and has not been visually verified on the target Intel HD 4000 machine. Edit Mode vertex/edge/face picking and occlusion behavior remain separate follow-up work.

## Object transforms (keyboard modal foundation)

- **G:** begin Move; move the mouse to adjust, optionally press **X**, **Y**, or **Z** to constrain to a world axis, then **Enter** to confirm or **Esc** to restore the starting transform.
- **R:** begin Rotate; mouse movement rotates around the selected axis (Y is the default); press **X/Y/Z** to choose an axis, then **Enter** or **Esc**.
- **S:** begin uniform Scale; mouse movement adjusts the selected object's uniform scale; **Enter** confirms and **Esc** restores the starting value.
- Object rotation is now stored on X, Y, and Z and applied consistently to object rendering and Edit Mode component projection.

This is an initial modal interaction pass, not full Blender parity: free Move currently uses a simple viewport-plane mapping, Scale remains uniform (axis-constrained scale is not implemented), and the legacy mouse gizmo path remains available. Transform undo/redo and snapping are not implemented yet.

## Modifier stack (Stage 6)

Modifiers are evaluated non-destructively for viewport rendering; Edit Mode continues to operate on the original control mesh.

- **Ctrl + 1:** add Subdivision, or increase the last Subdivision modifier up to level 2.
- **Ctrl + Alt + 1:** toggle the last Subdivision modifier on/off.
- **Ctrl + Shift + 1:** remove the last Subdivision modifier.
- **Ctrl + 2:** add a Solidify modifier (default thickness 0.1).
- **Ctrl + 3:** add a non-destructive X Mirror modifier (only one Mirror entry is added).
- **Ctrl + Alt + 3:** toggle the Mirror modifier on/off.
- **Ctrl + Shift + 3:** remove the Mirror modifier.
- **Ctrl + 4:** add a non-destructive Bevel modifier. It bevels eligible manifold edges in the evaluated mesh.
- **Ctrl + Alt + 4:** toggle the last Bevel modifier on/off.
- **Ctrl + Shift + 4:** remove the last Bevel modifier.
- Select a Bevel row, then **Ctrl + Plus / Equals** or **Ctrl + Minus** to adjust width (0.01–0.45); use **Ctrl + ]** / **Ctrl + [** to adjust segments (1–8).
- **Ctrl + Alt + 2:** toggle the last Solidify modifier on/off.
- **Ctrl + Shift + 2:** remove the last Solidify modifier.

The modifier list, enabled state, and selected row are shown in the Outliner properties area. Click a modifier row to select it. Use Ctrl + Plus / Equals or Ctrl + Minus to adjust its value: Subdivision levels stay between 1 and 2, while Solidify thickness changes in 0.05 steps within 0.01–1.0. Use Ctrl + Page Up / Page Down to move the selected modifier up or down in the stack. Modifiers are evaluated in stack order. Subdivision is capped at two levels for older integrated GPUs. Mirror reflects the evaluated mesh across local X and welds vertices that lie on the mirror plane; it currently has no clipping or bisect option. Bevel is evaluated non-destructively across manifold edges shared by exactly two faces, with width and segment controls; to keep the older integrated GPUs responsive, it skips source meshes with more than 256 edges. Bevel corners and dense/non-manifold meshes may therefore need manual edge beveling instead. Project persistence is planned for the file-format stage.

## Shared add-on architecture

The project is being designed so reusable modeling systems can later be installed in the sibling Nwras Animator as add-ons. The portability contract, package layout, shared SDK boundary, compatibility rules, and final-stage migration plan are documented in [docs/ADDON_PORTABILITY.md](docs/ADDON_PORTABILITY.md). Dynamic add-on loading and cross-application integration are not implemented yet.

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

## Edit Mode component transforms and modeling controls

In Edit Mode, select a Vertex, Edge, or Face and use:
- `G`: move the selected component; press `X`, `Y`, or `Z` to constrain movement to a world axis; Enter confirms and Esc cancels.
- `R`: rotate the selected component around its median; `X/Y/Z` choose the local rotation axis.
- `S`: uniformly scale the selected component around its median.
- `E`: interactive face extrusion; move the mouse to set extrusion distance, Enter confirms, Esc cancels.
- `I`: interactive face inset; move the mouse to set inset amount, Enter confirms, Esc cancels.
- `X`, Delete, or Backspace: remove the selected vertex, edge (including adjacent faces), or face.

Object transform gizmo hit-testing is disabled in Edit Mode so clicks select mesh components instead. These are initial modal mesh-editing tools. Multi-component selection, snapping, proportional editing, and full Blender behavior are not yet implemented. Scale is uniform by default; `X/Y/Z` constrains it to a local component axis.
