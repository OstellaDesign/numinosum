# Numinosum

Numinosum is a Windows studio for exploring 30 dynamical-system presets. Pick a system such as Lorenz, Aizawa, a Sprott flow, or Cosmopoiesis 3D, change its parameters, and see how its trajectory takes shape. Drag to orbit, right-drag to pan, and scroll to zoom.

[Watch Numinosum in action](https://ostella.design/applications/numinosum/)

![Numinosum shows the colored Cosmopoiesis 3D attractor and its V-Tax control set to 0.300](docs/images/numinosum-cosmopoiesis.png)

*Cosmopoiesis 3D at its default V-Tax, with the parameter and sampling controls visible.*

- Color the trajectory by velocity, time, or position. Adjust sampling and point size to change the rendering.
- Press **Space** to toggle auto-rotation or **R** to reset the view.
- Choose **Export PNG** or press **Ctrl+E** or **Ctrl+S** to save the rendered canvas.
- Cosmopoiesis 3D has a **V-Tax** control with an operational default of **0.300**. Each system shows the controls it uses.

## Windows preview

Download the unsigned `numinosum.exe` for Windows x64 from the [preview release](https://github.com/OstellaDesign/numinosum/releases/tag/v0.1.8). Open it from a writable folder and press **1** or choose **Initialize Sequence**. The app draws its 3D point clouds in software. Its portable settings, logs, and default exports live in `data` beside the executable.

[Build from source](build.md) · [Third-party notices](third_party/index.md)

## Gradus identity

**ARCHITECTUS · The Architect.** Numinosum makes the structure of a dynamical system visible as its trajectory develops. [Explore the Gradus identities](https://github.com/OstellaDesign#gradus-identities)

## About this project

I’m a graphic designer by trade, and I vibe-coded Numinosum with AI assistance as a hobby. I use it to explore mathematical forms. Constructive feedback and bug reports are welcome.

Made by **OstellaDesign**. First-party source uses [GPL-3.0-or-later](LICENSE).
