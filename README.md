<a href="https://github.com/OstellaDesign/OstellaDesign/blob/main/gradus/numinosum.md"><img src="assets/numinosum.png" width="72" height="72" alt="Numinosum app icon" align="right"></a>

# NUMINOSUM

NUMINOSUM is a native Windows app for turning dynamical systems into sculptures you can edit, fly through and export. Start with a built-in system such as Lorenz, Aizawa or Cosmopoiesis, or write your own map or flow. One scene carries your equation, samples, material and camera across eight workspaces.

**[Download Numinosum for Windows x64](https://github.com/OstellaDesign/numinosum/releases/latest/download/numinosum.exe)** · [Release notes, source, and checksums](https://github.com/OstellaDesign/numinosum/releases/latest)

[See NUMINOSUM in use](https://ostella.design/applications/numinosum/)

![The Aizawa attractor rendered as a luminous point cloud in PLASMA](docs/images/numinosum-sculptura.png)

## Workspaces

| Workspace | What you can do |
| --- | --- |
| **Sculptura** | Give an orbit a material, render particles or volume, adjust light and reveal the interior with cut planes. |
| **Equatio** | Edit discrete maps and RK4 flows in 2–8 dimensions. Build magnetic rings or explore inverse Julia branches. |
| **Navigatio** | Orbit, fly freely, descend to a sample or record a flight as camera keys. |
| **Genesis** | Grow branches from an orbit or imported cloud, scrub the growth history and animate particle emission. |
| **Speculum** | Select a sample in linked projections, a return plot or a section. Compare finite estimates of period and geometry. |
| **Inquisitio** | Scout parameter ranges, keep a sheet of candidates and open orbits directly from a parameter atlas. |
| **Cinema** | Compose keyframes and render PNG frames or an MP4 with FFmpeg. |
| **Opificium** | Export a reopenable PNG up to 8K, PLY points or a mesh in OBJ, STL or GLB. |

Try changing a parameter in Equatio, then use Sculptura to choose a material. Double-click the form to descend into it. Press **R** to reset the view. Export a PNG and drop it back into NUMINOSUM to recover the scene and timeline. See the [full workspace guide](sources/FERRUM/COMPLETE/numinosum/studio_guide.md).

## Run on Windows

Save `numinosum.exe` in a writable folder and open it. Press **1** or choose **Open NUMINOSUM**. Use Windows x64 with a graphics driver that supports desktop OpenGL 3.3. Settings, logs and default exports live in `data` beside the executable.

The portable download opens in **AETHER**, with the FERRITE LATTICE example selected. Choose **Aizawa** from the system menu and **PLASMA** in Sculptura to see the view shown above. The equation editor and import tools also work with your own data.

Cinema can render PNG frames directly. To encode MP4, put an FFmpeg build with `libx264` on your PATH or place `ffmpeg.exe` next to `numinosum.exe`.

The executable is unsigned. To check your download, run `Get-FileHash .\numinosum.exe -Algorithm SHA256` in PowerShell from the download folder and compare the result with [SHA256SUMS.txt](https://github.com/OstellaDesign/numinosum/releases/latest/download/SHA256SUMS.txt).

## Build from source

See the [Windows build guide](build.md) for dependencies, compilation, and tests.

## Gradus identity

**[NUMINOSUM](https://github.com/OstellaDesign/OstellaDesign/blob/main/gradus/numinosum.md) · The Numinous.** The pale yellow of Lumen and the violet of Arcanum frame a form as it takes shape.

## About this project

I’m a graphic designer who builds software as a hobby with AI assistance. Try it on your own setup before relying on it for important work. Bug reports and constructive feedback are welcome.

Made by **OstellaDesign**. First-party code is available under [GPL-3.0-or-later](LICENSE). [Third-party notices](third_party/index.md)
