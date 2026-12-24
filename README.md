# APEX SKATE 3D — Sunset Bay Metropolis

An advanced, open-world **3D Skateboarding Game & PBR Graphics Engine** written in modern **C++20** with **OpenGL 4.1 Core**, real-time **Physically Based Rendering (PBR)**, **3-Cascade Shadow Maps**, **Atmospheric Sky Scattering**, **SSAO**, **5-Mip HDR Bloom**, **ACES Filmic Tone Mapping**, **Spatial BVH 3D Physics**, **Procedural Spatial Audio**, **Instant 30s Highlight Replay**, and **6 Seamless Skate Districts**.

---

## Key Features

### Next-Gen 3D PBR Visuals
- **Cook-Torrance Microfacet PBR Pipeline**: GGX normal distribution, Smith geometry shadowing, Schlick Fresnel, normal mapping, packed ORM (AO / Roughness / Metallic / Emissive) maps, and wet-asphalt reflection roughness modulation.
- **Procedural High-Resolution PBR Material Synthesizer**: 18+ procedural textures generated at startup (plaza concrete, troweled bowl concrete, wet asphalt with puddles, brushed galvanized steel, marble plaza tiles, birch plywood, brick, corrugated shipping containers, glass skyscrapers, neon signage, grip tape, and 6 custom skateboard deck graphics).
- **3-Cascade Directional Shadow Maps (CSM)** with 2048x2048 depth array and 9-tap Poisson-disk PCF soft shadows.
- **Dynamic Procedural Atmospheric Sky**: Real-time Rayleigh/Mie scattering, animated FBM clouds, golden hour sunsets, starry nights, and dynamic streetlamps & stadium floodlights (up to 16 active dynamic point lights).
- **Multi-Pass HDR Post-Processing**: Half-res SSAO, 5-mip Dual-Kawase HDR Bloom, speed-reactive chromatic aberration & vignette, ACES filmic tone mapping, and FXAA.
- **GPU-Instanced HDR Particle System**: Metallic grind sparks with bounce & HDR bloom, powerslide urethane smoke, landing dust rings, trick burst celebrations, and sunlit atmospheric dust motes.

### Sunset Bay Metropolis — 6 Seamless Open-World Districts (600m x 600m)
1. **Downtown Concrete Plaza** — Tiered marble ledges, 10-stair handrail, dual Hubba ledges, fountain transfer gap, long kinked S-rails, and neon skyscraper skyline.
2. **Venice Pool & Bowl Park** — Deep oval concrete bowl with 360° coping grind ring, spine transfer, and palm-lined boardwalk.
3. **X-Games Mega-Ramp Arena** — 22m drop-in tower, speed boost strip, massive canyon gap jump, and colossal 11m vert quarter-pipe wall with stadium floodlights.
4. **Industrial Dockyard** — Stacked shipping containers with rooftop ramp bridges, double-kink crane rails, and brick quarter-pipes.
5. **Sunset Boulevard Hill Bomb** — 130m elevated downhill asphalt bomb with speed pads, dual curb rails, and bottom catcher quarter-pipe.
6. **Vert Halfpipe & Street League Arena** — Competition 5m vert halfpipe, euro-gap funbox, and pro A-frame street rail.

### Deep Skate Physics & Trick Engine
- **Accelerated Spatial BVH** over all world collision geometry with smooth normal interpolation for curved transitions, vert pumping, carving, and powerslides.
- **Magnetic Spline Rail Grinding** with real-time balance meter wobble, sparks, and 12+ grind/slide tricks (*50-50, 5-0, Nosegrind, Boardslide, Lipslide, Feeble, Smith, Crooked, Overcrook, Bluntslide, Noseblunt, Darkslide*).
- **Full Flip & Grab Trick Repertoire**: *Kickflip, Heelflip, Pop Shuvit, 360 Flip, Laser Flip, Hardflip, Inward Heelflip, Impossible, Indy, Melon, Mute, Nosegrab, Tailgrab, Method Air, Benihana, Japan Air, Rocket Air*.
- **Apex Flow Special Meter**: Unlocks signature special tricks (*Supernova 360 Flip, Miracle Whip, Christ Air, Darkslide*) and glowing deck aura.
- **Manuals & Reverts**: Chain street and vert combos endlessly with stale-trick decay, switch stance bonuses (+20%), and named world gaps.

### Procedural Spatial Audio, Instant Replay & Modes
- **miniaudio Real-Time Synthesizer**: Procedural wheel rumble & concrete seam clicks, metallic rail grind resonance, powerslide screech, ollie pop, landing thud, trick chimes, and optional chill sunset synthwave groove.
- **30-Second 60Hz Ring-Buffer Instant Replay**: Press `R` anytime to scrub timeline, adjust slow-mo (`0.25x / 0.5x / 1.0x`), and switch between **Dynamic Follow**, **Skate-Video Fisheye**, **Orbit**, and **Free Drone** cameras.
- **Game Modes & Progression**: Free Skate, 2-Minute Classic Score Attack (Bronze/Silver/Gold/Apex Platinum medals), S-K-A-T-E Letter Hunt, Golden Tapes, and JSON-persisted Skate Shop customization.

---

## Controls

| Action | Key |
|---|---|
| Push / Brake | `W` / `S` (or `Up` / `Down`) |
| Carve / Air Spin | `A` / `D` (or `Left` / `Right`) |
| Ollie (Hold to charge, Release to pop) | `Space` |
| Flip Trick (combine with WASD) | `J` |
| Grab Trick (hold + WASD in air) | `K` |
| Grind / Slide (near rail or coping) | `L` |
| Manual / Nose Manual | `M` |
| Revert (right after landing) | `F` |
| Powerslide | `Shift` |
| Fast Air Spin Left / Right | `Q` / `E` |
| Cycle Camera Mode (Follow / Fisheye / Orbit / Drone) | `C` |
| Instant Highlight Replay Editor | `R` |
| Fast-Travel to Districts 1–6 | `1` – `6` |
| Command Center (Settings, Sky, Skate Shop, Challenges) | `Esc` |

---

## Building from Source

Requires CMake 3.20+ and a C++20 compiler. All external dependencies (`GLFW`, `GLM`, `Dear ImGui`, `nlohmann/json`, `miniaudio`, `GoogleTest`) are fetched automatically via CMake `FetchContent`.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/ApexSkate3D
```
