# NUMINOSUM

NUMINOSUM connects eight workspaces around one scene. Explore an orbit, grow a sculpture from it, fly through it, or turn it into a film, print or mesh.

Open **NUMINOSUM** from the fleet or run `FERRUM/EXE/NUMINOSUM.exe`. The sculpture stays in the center. The left rail changes workspaces. **Tools** folds the right inspector, **Focus** gives the stage the whole client area, and **F11** brings the controls back.

The top bar keeps the system, Grand Codex, Draw, Open, Compare and Export PNG available across all eight workspaces. Draw loads a random Codex entry. In a narrow window the rail uses icons. Hover for names and shortcuts. Press **Ctrl+1** through **Ctrl+8** to jump directly.

## A first flight

1. NUMINOSUM opens on FERRITE LATTICE in **AETHER**, a particle view of the orbit. Choose **Aizawa** from the system menu to explore the form in the showcase. In **Sculptura**, pick JADE to give it a surface, then try Half and Whole. Compare freezes the left side. Drag the seam to inspect changes.
2. In **Genesis**, pick DENDRITES and press Grow. Drag Growth % back to see where it began. Try PLASMA in Sculptura to see individual branch samples.
3. In **Speculum**, click a point in a projection or Shift-click the sculpture. Press Descend to travel there. **R** returns you to orbit.
4. In **Cinema**, append a Fly-through using that sample as the target. Scrub Time or click Preview. Try Draft at 24 FPS first. Choose MP4 + frames to render into a fresh folder.
5. In **Opificium**, pick a print size and Render PNG. Drop the print into NUMINOSUM to recover the scene and timeline.

## 1 · Sculptura

**AETHER** and **PLASMA** use additive point sprites. Velocity, time and position color the orbit. **AURUM**, **VITRUM**, **CINIS** and **OSSA** shade the sampled density surface. **JADE**, **CERA** and **MARMOR** add GGX highlights, simulated subsurface scattering and procedural veining. **NEBULA** and **FUMUS** integrate luminous and smoke-like volumes. The lighting and glass are artistic approximations.

At high particle workloads, the live viewport draws a subset of the samples. Picking, measurements, prints, films and geometry exports use the full scene.

Density sets the surface threshold. Breathe changes only the displayed contour or particle light. Use the palette swatches to select endpoints. The front cut follows the camera. The three World cuts stay fixed to the fitted cube. Surface blur uses reconstructed depth. Each pinned cloud fits its own cube and shares the current camera. Export PNG prints the active scene without the comparison, map, labels or marker.

## 2 · Equatio

Choose **Cosmopoiesis** in the top bar to get the editable rule. The other systems have dedicated integrators. Canon, Legacy and Day Zero, under the Viscosity dial, set viscosity. The legacy Rössler and Hyper Chen approximations integrate three coordinates. Use the expression editor for a full four-coordinate flow.

- **Ring** shows the live rows in the inspector, under the NUMINOSUM, TRIQUETRA and 4D tabs. Click a signed term or the final sine/cosine. Spin adds to the first frequency and subtracts from the second. Anchor adds to each signed μ. The 4D tab closes the ring through w. XW and the other five plane rotations change the projection. The 5D+ control successively mixes the extra coordinates into the visible axes.
- **Rule word & feedback** repeats an A/B word. A runs the rows on screen. B runs the all-positive ring with the same Spin and Anchor. Cycle, reflection, swap and XY turn feed the next state. Projection rotations are separate.
- **Seed & precision** accepts typed values and x–y dragging. Choose the CARBON experiment, pin the diagonal, then nudge z by 10⁻¹². The standard opening seed already includes that nudge.
- **Expression** takes two through eight right-hand sides separated by semicolons. The order is `x y z w u v r s`. Use `a b c` for Alpha, Mu and Epsilon, `k` for viscosity and `t` for step or time. Multiplication needs `*`. Operators include `+ - * / ^`. The editor accepts `sin cos tan tanh sqrt cbrt abs log exp atan floor` and `pi phi e root3`. Select text and click a function under Syntax & terms to wrap it. The last valid scene stays visible during syntax errors.
- In map mode each expression returns a new coordinate. Flow mode uses the expressions as derivatives and steps with RK4. Lagged coordinates `lx ly lz lw lu lv lr ls` use a fixed number of previous steps, initially filled with the seed. The lag value stays fixed within each RK4 step. Try `1-1.4*x^2+y; 0.3*x` as a map or `-y; x` as a flow.
- **Magnetic ring** adds four softened signed forces to the first three coordinates. Choose a pole, drag it or load its position from the Codex. Force zero disables that pole.
- **Quaternion Julia** and **Bicomplex Julia** sample inverse quadratic branches with a four-component constant. The bulb uses inverse spherical power eight. The branch selector constrains parity. Depth restarts from the seed after that many steps. The random seed reproduces the branch sequence. These are sampled inverse orbits.

## 3 · Navigatio

Orbit with the mouse. Right-drag pans, the wheel zooms and a double-click descends to a visible feature. In Fly, drag to aim, **WASD** moves, **Q/E** lowers or raises and **Shift** boosts. Witness follows ordered samples. The inset map shows x–z and altitude. **R** fits the scene again.

Pilgrimage moves between two sets of Codex coordinates. FOV, under Flight, sets the field of view across the shorter side of the canvas. Record stores a position as a key or records a flight at two keys per second. Stop recording to enter Cinema. Keys append to the current timeline, up to 128.

## 4 · Genesis

Growth seeds come from dense regions of the current source. DLA launches local random walkers. FULGUR favors descending tips, DENDRITES favors persistent branches, CORALLIUM biases upward, CRYSTALLUM follows axes, PRUINA spreads in a plane, RADIX favors downward roots, and MYCELIUM adds bridges. Growth % reveals the same ancestry in order. Original returns to source geometry.

Run particles activates a GPU display layer. Its modes emit with finite life, accumulate in loops or dissolve and reform. Wind, gravity, drag, turbulence, pull, streams and trails shape the motion. Clock scrubs the display. The observer and geometry exports read the underlying samples. Choose AETHER or PLASMA to see the moving particles.

## 5 · Speculum

The sample number is zero-based. The return plot pairs successive x values. Section uses linear interpolation across upward crossings of the fitted z midpoint. Clicking a crossing selects the preceding sample. Descend and Follow jump to the chosen index.

Period searches projected coordinates for repeats up to lag 128. The ring λ estimate averages 1,536 renormalized finite perturbations after warmup. Box slope compares occupied cells on 16³ and 32³ grids. Cyclic overlap tests centered grid cells under axis permutation. Island counts use six-neighbor grid connectivity. These finite estimates depend on resolution and sample length. Growth, PLY and inverse orbits show sample order only.

## 6 · Inquisitio

Start scouting draws local coordinates, Codex entries or a wider uniform sample. Each trial uses 2,048 ring points after warmup. The default excludes detected short repeats. Other filters use short cycles, grid islands, two-seed mean separation, near-zero estimated λ, cyclic overlap, approximate slope or NUMINOSUM versus TRIQUETRA mean separation. These are search leads. Click any thumbnail to load its coordinates and rule. Save sheet writes the accumulated recipes and thumbnails. Open loads them again.

Map current ring uses the selected span. Gold and blue encode positive and negative finite λ on the Alpha–Mu plane. The seed plane colors finite means as a basin proxy. Forward and reverse sweeps carry the final ring state through Alpha columns. Each column restarts the rule word. Click a calculated location to load its orbit. The divider resizes the pane that holds the map and the scout thumbnails.

## 7 · Cinema

Add keys manually, record in Navigatio or append an orbit or fly-through. Click a thumbnail to recall a key. Replace, reorder or remove the selection. Positions use a Catmull–Rom spline. Angles, lens, lighting, compatible parameters and growth interpolate. Discrete choices such as model and material cut at keys. The preview waits for calculations and can run slower than the final frame rate.

Shutter sets temporal samples per frame. Output ranges from 640 × 360 to 4K. PNG frames remain available if encoding stops. The inspector keeps the name of the last take folder, with its full path on hover. For MP4, use the ARMISTICE FFmpeg installation, put an FFmpeg build with `libx264` on your PATH, or place `ffmpeg.exe` next to NUMINOSUM. Choose… in the Sound row optionally selects local audio for that export. Re-select the audio after reopening. The movie contains the rendered frames. Use a print or JSON scene to retain all keys.

## 8 · Opificium

Prints use tiled rendering up to 7680 × 4320. A NUMINOSUM PNG stores a recipe in its metadata. Keep the original file because an external editor can strip metadata. JSON saves the scene and timeline independently.

PLY exports uncut XYZ and RGB samples. Open accepts ASCII PLY with x, y, z as the first three vertex properties and optional red, green, blue immediately after. The limit is two million vertices. Imported-cloud recipes refer to the original PLY by filename. Load that same file first. CSV records node, parent and bridge indices with −1 for no connection.

OBJ, STL and GLB use marching tetrahedra on the density grid. Stride coarsens the mesh. Shell removes the interior after a chosen number of erosion layers. Zero leaves a solid. STL spans a 100 mm reference cube. World cuts apply, while the view cut and optical effects stay visual. Edge inspection counts missing, repeated and incorrectly oriented edge pairs. Check scale, clearances, supports and printable thickness in a slicer.

**Shortcuts** — Space toggles camera motion, V cycles camera modes, P restores system defaults, Ctrl+F searches the Codex, Ctrl+B toggles Tools, Ctrl+E or Ctrl+S exports PNG. Escape exits Focus, stops a journey, leaves flight or cancels computation before closing.
