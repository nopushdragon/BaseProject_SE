# GLFW 3.5.1 — BaseProject_SE integration

This directory contains the complete, unmodified official GLFW source distribution,
including public headers, platform backends, CMake files, documentation, examples,
tests and dependency notices. `LICENSE.md` is the upstream Zlib license.
`UPSTREAM.json` records the version, download URL and archive SHA-256.

Source: [official 3.5.1 release](https://github.com/glfw/glfw/releases/tag/3.5.1).
API references: [context and event loop](https://www.glfw.org/docs/latest/quick.html),
[input and focus](https://www.glfw.org/docs/latest/input_guide.html),
[framebuffer size and window lifecycle](https://www.glfw.org/docs/latest/window_guide.html).

`glfw.vcxproj`, `INTEGRATION.md` and `UPSTREAM.json` are project integration files.
The MSBuild project selects the same Win32/common/null source files as upstream
`src/CMakeLists.txt`. It compiles a static `glfw3.lib` automatically through the
game's project reference. No package manager, download, preinstalled GLFW, GLFW DLL,
absolute library path or CMake installation is needed to build this solution.

Supported solution configurations: Debug/Release × Win32/x64. The library uses the
matching `/MDd` or `/MD` runtime. MSVC v143 is the default; v145 is selected when
only that newer toolset is installed, matching the game project. Windows SDK 10 is
required. Generated `.lib`, `.obj` and `.pdb` files remain in
`build/<Platform>/<Configuration>/` and are excluded from Git; all sources needed
to regenerate them are committed. GLEW remains in `SimpleGame/Dependencies`.

Other operating-system backends are included as upstream source, but the game still
uses Windows APIs for fonts, monitoring and resource paths. This migration validates
Windows x86/x64 builds; it does not add Linux/macOS support for the game.

To upgrade, replace the upstream distribution, update the version/hash and compare
the upstream source list against `glfw.vcxproj`. Rebuild all four configurations and
run the tests and backend comparison described in `../../docs/glfw-migration.md`.
