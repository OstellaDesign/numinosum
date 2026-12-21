<a href="https://github.com/OstellaDesign/OstellaDesign/blob/main/gradus/numinosum.md"><img src="https://raw.githubusercontent.com/OstellaDesign/OstellaDesign/main/assets/gradus/numinosum.png" width="72" height="72" alt="NUMINOSUM · The Numinous" align="right"></a>

# NUMINOSUM

Numinosum is a Windows studio for exploring 30 dynamical-system presets. Pick a system such as Lorenz, Aizawa, a Sprott flow, or Cosmopoiesis 3D, change its parameters, and see how its trajectory takes shape. Drag to orbit, right-drag to pan, and scroll to zoom.

**[Download Numinosum for Windows x64](https://github.com/OstellaDesign/numinosum/releases/latest/download/numinosum.exe)** · [Release notes, source, and checksums](https://github.com/OstellaDesign/numinosum/releases/latest)

[Watch Numinosum in action](https://ostella.design/applications/numinosum/)

![Numinosum shows the colored Cosmopoiesis 3D attractor and its V-Tax control set to 0.300](docs/images/numinosum-cosmopoiesis.png)

*Cosmopoiesis 3D at its default V-Tax, with the parameter and sampling controls visible.*

- Color the trajectory by velocity, time, or position. Adjust sampling and point size to change the rendering.
- Press **Space** to toggle auto-rotation or **R** to reset the view.
- Choose **Export PNG** or press **Ctrl+E** or **Ctrl+S** to save the rendered canvas.
- Cosmopoiesis 3D has a **V-Tax** control with an operational default of **0.300**. Each system shows the controls it uses.

## Run on Windows

Save `numinosum.exe` in a writable folder and open it. Press **1** or choose **Initialize Sequence**. The app draws its 3D point clouds in software. Its settings, logs, and default exports live in `data` beside the executable.

The executable is unsigned. To check your download, run `Get-FileHash .\numinosum.exe -Algorithm SHA256` in PowerShell from the download folder and compare the result with [SHA256SUMS.txt](https://github.com/OstellaDesign/numinosum/releases/latest/download/SHA256SUMS.txt).

## Build from source

See the [Windows build guide](build.md) for dependencies, compilation, and tests.

## Gradus identity

**[NUMINOSUM](https://github.com/OstellaDesign/OstellaDesign/blob/main/gradus/numinosum.md) · The Numinous.** The pale yellow of Lumen and the violet of Arcanum frame a point cloud as it takes shape. The 0.1.8 download still shows the earlier ARCHITECTUS mark.

## About this project

I’m a graphic designer who builds software as a hobby with AI assistance. Try it on your own setup before relying on it for important work. Bug reports and constructive feedback are welcome.

Made by **OstellaDesign**. First-party code is available under [GPL-3.0-or-later](LICENSE). [Third-party notices](third_party/index.md)
