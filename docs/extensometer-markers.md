# Extensometer markers

The optical extensometer measures strain from the distance between **two coloured dots** on the specimen. How well the dots are made and placed decides how exact the strain is. This page describes the markers that are used at USN and how to make them. The camera and its holder are in the [suggested extensometer setup](extensometer-setup.md).

All the files are attached to the **[extensometer-tracking-marker release](https://github.com/ravo10/lr10k-2027/releases/tag/extensometer-tracking-marker-2.0)**:

| File | What it is |
|---|---|
| `ekstensometer-tracking-markers-A4.fs` | A sheet of marker circles for an A4 page, for FlexiDESIGNER 12 |
| `ekstensometer-tracking-markers-A4.dxf` | The same sheet as `.dxf`, for other laser software |
| `tensile-tester-extensiometer-placement-guide-v2.zip` | A 3D-printable guide that places the two markers: the bottom part (`…placement-guide.STL`), the top plate with the openings 50 mm apart (`…top-50mm.STL` / `.3mf`, with its `.svg`), and the SolidWorks files (`.SLDPRT`, assembly `.SLDASM`) |
| `tensile-tester-specimen-3D-print.zip` | 3D-printable test specimens; one is 1 mm thick and fits the placement guide |

## The marker

| | Recommended | Why |
|---|---|---|
| **Shape** | A round dot | The software finds the centre of each dot to a fraction of a pixel; a clean circle gives the most exact centre. |
| **Size** | **Ø5 mm** | Large enough to cover many pixels in the camera image, small enough that the centre is well defined. |
| **Colour** | **Bright green, #00FF00** | The software's default marker colour (*Color Segmentation (HSV)* > *Default* in the extensometer window). Green stands out from metal, grey and black specimens, and from the machine. |
| **Surface** | Matt paper (0.1 mm A4) | No reflections, and thin enough to follow the specimen without stiffening it. |
| **Gauge length L0** | **50 mm** between the centres | Set by the placement guide (the first version: 60 mm). A longer L0 gives finer strain; it must fit on the specimen's parallel length and in the camera image. |

Use only two dots of the marker colour in the camera image: other green objects (tape, labels, clothing) can be mistaken for markers. *Region of Interest* in the extensometer window hides the sides of the image if needed.

## Making the markers (laser cutter)

1. **Print** an A4 sheet of 0.1 mm paper completely in green #00FF00 (a full-page rectangle in any program). Matt paper is best.
2. **Cut** the circles with a laser cutter, from `ekstensometer-tracking-markers-A4.fs` (FlexiDESIGNER 12) or `ekstensometer-tracking-markers-A4.dxf`. The circles in the files are **Ø6 mm**: the laser burns away about 1 mm, so the markers come out **Ø5 mm**. With another laser or other settings, measure one marker and adjust the circle size if needed.
3. Settings used on an **Epilog Laser Fusion M2 32 / 40 (Model 13000 / 14000)** for paper:

   ![Epilog Laser Fusion M2 settings for cutting the paper markers](extensometer/epilog-fusion-m2-paper-settings.png)

   In short: 600 DPI, CO2, Auto Focus, job type *Combined*, piece size 210 × 297 mm (A4), **Thickness 0.100** (the paper; the picture shows 0.300, use 0.100). The circles are cut with the **vector** settings: speed 90 %, power 20 %, frequency 100, *Power Comp.* on (raster: speed 50 %, power 50 %). Other laser cutters: start with a low power and test one circle first, so the paper is cut through without burning the edges.

Without a laser cutter, a Ø5 mm hole punch through the green paper, or round green stickers of about that size, also work. The edges must be clean and round.

## Placing the markers

1. 3D-print the placement guide from `tensile-tester-extensiometer-placement-guide-v2.zip`: the bottom part (`tensile-tester-extensiometer-placement-guide.STL`) and the top plate (`tensile-tester-extensiometer-placement-guide-top-50mm.STL` or `.3mf`, also in this repository: [docs/extensometer/](extensometer/tensile-tester-extensiometer-placement-guide-top-50mm.STL)):

   ![The top of the placement guide: two Ø5 mm openings 50 mm apart, the tensile test side on the left and the extensometer side on the right](extensometer/placement-guide-top-50mm.png)

2. Lay the guide on the specimen and put one marker in each opening, so the two centres are **50 mm apart** and on the specimen's centre line, inside the parallel length.
3. Glue them flat (for example with a glue stick or thin double-sided tape). Raised edges cast shadows and make the dot look smaller on one side.
4. Measure the real distance between the centres with a caliper, (outer edge to outer edge + inner edge to inner edge) ÷ 2, and type it as **L0** in the extensometer window (50 mm if you have no caliper).

> **Why 50 mm and not 60 mm.** The printed specimen's parallel length is 60 mm. With markers 60 mm apart (the first version of the guide) their centres sat right where the shoulders start (see [Test specimens](#test-specimens-3d-printing)). At 50 mm they sit about 5 mm inside each end, where the stress is even, and the specimen is more likely to break between them.
>
> - **Without a guide:** mark the middle of the specimen (75 mm from either end) lightly with a pencil on the centre line, and put one marker centre 25 mm on each side of it.
> - The markers are fewer pixels apart than at 60 mm, which makes the strain a little coarser. Move the camera a little closer, or zoom in, so the markers are again far apart in the image.
> - The 60 mm top plate is still in the zip as SolidWorks part (`tensile-tester-extensiometer-placement-guide-top.SLDPRT`) for specimens with a longer parallel length.

## Test specimens (3D printing)

`tensile-tester-specimen-3D-print.zip` contains specimens for 3D printing, for practising or for testing printed materials. The 1 mm thick specimen fits the placement guide. Size: 150 mm long, 10 mm wide in the parallel part, 20 mm wide grip ends that are 23 mm long. The parallel part (the part with the same cross-section, Lc) is 60 mm long. The placement guide puts the markers 50 mm apart, about 5 mm inside each end of it, where the stress is even (ISO 6892-1 recommends Lc ≥ L0 + 1.5·√S0 for flat specimens: for L0 = 50 mm, at least about 55 mm). Markers 60 mm apart would sit right where the shoulders start; for that, the parallel length would need to be 65-70 mm. Without the extensometer this does not matter: type Lc (60 mm) as L0.

![A 3D-printable tensile specimen with its main dimensions (mm)](extensometer/tensile-tester-specimen-3D-print.png)

## In the software

1. *View* > *Extensometer*, switch the camera on.
2. Under *Color Segmentation (HSV)*, press **Pick from image** and click the middle of one marker in the camera image: the software takes the marker's real colour under this light (from the full-resolution camera frame) and sets the colour ranges from it, with room for shading at the marker's edges. *Default* (green) and the *Target Color* box also work. White or black markers cannot be picked (they have no colour): press **White** or **Black** instead; use them on a dark or a light specimen respectively. The *Mask (binary)* or *Side by side* tab must show the two dots as white, round blobs, and nothing else.
3. Type L0 (50 mm with the placement guide, or the distance you measured). *Tracking* must show **2 markers**.
4. *Set zero point* (F6) also zeroes the optical extension.

More about the extensometer (resolution, smoothing, dead-band, recording) is in the [user guide](index.md#optical-extensometer).

## Example: an FDM 3D-printed PLA specimen

A test at USN (December 2026) on an FDM 3D-printed PLA specimen, with the optical extensometer:

- **Markers:** two red-brown dots on the green specimen, 50 mm apart. A marker colour far from the specimen's colour is easy to find (set it with *Pick from image*).
- **Camera:** a plain USB webcam on a stand in front of the machine, square to the specimen. Lowering *Auto Exposure* (*Camera Properties*) gave a steadier tracking: a brighter picture makes the dots' edges bleed into the specimen, and the camera's own exposure changes move them from frame to frame. After changing it, press *SET L0 / RESET* and check *Measured noise*.
- **Result:** a smooth stress-strain curve up to about 50 N/mm² (UTS), with the E-modulus limits, the proportional limit, the yield strength and the UTS marked on it. The specimen broke in the parallel part, between the markers.

| The setup | After the test |
|---|---|
| <img src="extensometer/example-pla-setup.jpg" width="380" alt="A USB webcam on a stand in front of the LR 10K, pointing at the green PLA specimen in the grips"> | <img src="extensometer/example-pla-broken.jpg" width="380" alt="The broken green PLA specimen in the grips, with one red-brown marker on each half; the break is between the markers"> |

<img src="extensometer/example-pla-graph.jpg" width="640" alt="The software after the test: the stress-strain curve with the points E-Lower, Prop. limit, Yield and UTS, at about 50 N/mm²">

**The files from this test** (specimen 10 × 1.6 mm, L0 = 50 mm, 29 mm/min), to open in the software or compare with your own:

| File | What it is |
|---|---|
| [pla-fdm-test.lr10k](extensometer/example-pla-2026-12-03/pla-fdm-test.lr10k) | The saved test: open it with *File* > *Open* |
| [pla-fdm-test.xlsx](extensometer/example-pla-2026-12-03/pla-fdm-test.xlsx) | The Excel report |
| [video-overlay.mp4](extensometer/example-pla-2026-12-03/video-overlay.mp4) | The extensometer's view: the tracked markers and the gauge line |
| [video-raw.mp4](extensometer/example-pla-2026-12-03/video-raw.mp4) | The camera picture, with the time and the strain |

<video src="extensometer/example-pla-2026-12-03/video-overlay.mp4" controls muted playsinline width="640"></video>

The videos are converted for web browsers. They are played at real speed: the camera gave about 7 frames per second but the files said 30, so the recordings played about 4 times too fast. This is fixed in the software: the videos are now recorded at the rate the camera really gives.

## How exact is it?

`tests/extensometer_pipeline_check.cpp` measures this with the real OpenCV, on every push (GitHub Actions, job *extensometer-opencv*). It draws camera frames with two green Ø14 px dots 400 px apart (at 800 x 600; everything scales with the resolution, so the markers span the same part of the picture), moves one dot a little each frame as in a test, and runs the camera thread's steps on each frame. It compares the strain the software measures with the true strain. The test runs with and without camera noise and uneven light (20 % darker on one side). It also runs the code from before the sub-pixel centre (*old*) on the same frames.

RMS strain error. These are the results with OpenCV 4.10, with camera noise and uneven light, averaged over 5 noise patterns:

| Camera | New | Old | New, in µm at L0 = 60 mm | Time per frame (new) |
|---|---|---|---|---|
| 800 x 600 | 0.0081 % | 0.0377 % | about 5 µm | 4 ms |
| 1920 x 1080 | 0.0035 % | 0.0099 % | about 2 µm | 22 ms |
| 3840 x 2160 (4K) | 0.0012 % | 0.0026 % | under 1 µm | 14 ms |

Without noise the new error is 0.0016 %, 0.0006 % and 0.0003 %. 4K is faster than 1080p because it is processed on a smaller working copy, and the centres are then refined in the full-resolution frame.

These are drawn frames: flat, sharp dots, no lens distortion, no blur, no flicker and no reflections. A real setup will be less exact. Treat the numbers as the limit the software itself sets, and use *Measured noise* under *Dead-band* (with the specimen at rest) to see what your camera and light give. In practice the camera, the light and the marker quality decide the accuracy, not the software.

To run it yourself (Linux or WSL with OpenCV, about 2 minutes):

```bash
g++ -std=c++17 -O2 -I main/LloydLR10KTensile tests/extensometer_pipeline_check.cpp -o extensometer_pipeline_check $(pkg-config --cflags --libs opencv4)
```

```bash
./extensometer_pipeline_check
```

It prints the OpenCV version and, for each case, the error of each noise pattern ([old/new]), the worst frame and any frames where a marker's sub-pixel centre failed (*whole-pixel fallbacks*). It fails if the new centre is not clearly better than the old one.

## Troubleshooting

| Problem | Try |
|---|---|
| Only 1 marker found, or the markers are lost now and then | Use *Pick from image* on a marker, with the specimen in place and the lab light on. More even light; check that both dots are in the image and not in shadow; pick the colour again with *Target Color* while the specimen is in place. |
| More than 2 markers found | Remove other green objects from the image, or narrow the *Region of Interest*. Look at the *Mask (binary)* tab to see what is found. |
| The strain jumps or drifts at rest | Reflections or a dot that is not flat. Use matt paper, glue the dots flat, and check *Measured noise* under *Dead-band* (should be about 0.01-0.04 px). If it also says *Whole-pixel centres in ... % of frames*, a marker is partly hidden (a grip or its shadow) or touches the edge of the region of interest: move the markers or the camera. |
| The dots look oval or ragged in the mask | The laser burnt the edges (lower the power), or the camera is not square to the specimen. |
