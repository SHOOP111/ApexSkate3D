# FREEWHEEL

A single-player, third-person skateboarding game set in Sunbreak City. The city, parks, skater, board and traffic are built with C++ geometry. The game runs offline.

## Play on Windows

1. Extract the entire ZIP to a folder. Keep the DLL, data and fonts with the game.
2. Launch Freewheel.exe on 64-bit Windows 10 or 11 with an OpenGL 3.3-capable graphics driver.
3. Press Enter on Ride. Hold W and F from the start of Solar Plaza. Stay straight as you go up the bank and lock onto the rail. Roll away to bank the line.
4. Try the same approach with a tap of J about a second after you start pushing. Let the flip finish as you reach the bank.
5. Press Tab for the city map. Use up and down for the park, left and right for the mode and Enter to start.

For lower-powered graphics, launch Play-Performance.bat. It starts windowed at 960 by 540 with reduced shadow and rendering resolutions. In the game, F3 cycles graphics quality and F4 toggles frame statistics. Resizing the window also changes the rendering resolution. F11 toggles fullscreen.

If the game reports missing assets, check that you extracted the folder. An OpenGL error means the current graphics driver could not create the required context. The game can run without an audio device. No internet connection, game account or external launcher is needed.

## Find a line

Every park has a launch point, five collectible wheels and a bonus objective. Skate there through the streets, or visit the map to travel instantly. Look for the yellow wheels above the pavement. Some require a jump.

| Spot | What to try |
| --- | --- |
| Solar Plaza | Link a flip and a stair rail for a 2,000-point line. |
| Cascade | Land a tre flip on the courthouse terraces. |
| Lagoon | Use a bowl transition to stay airborne for one second. |
| Switchyard | Hold one grind for six metres in the freight yard. |
| Swell | Launch from a transition and hold an Indy grab. |
| Neon Circuit | Carry enough speed to reach 45 km/h. Try the course at night. |
| Breakwater | Balance a manual for twelve metres on the boardwalk. |
| Dry Dock | Launch high and land a 360 over the channel. |
| Koi Garden | Land a double flip on the garden route. |

## Sessions and scoring

- **Free Skate** lets you explore, collect wheels and complete park objectives. Press B to mark a ground position and R to return. A bail also returns you to the marker.
- **Score Attack** gives you 90 seconds once you start moving. The yellow indicator shows your next medal target. An active line at the buzzer gets up to five seconds to roll out.
- **Gate Run** times each park separately. Ride through the yellow arch. The white arch previews the next gate. The arrow points to the current one. Bronze, silver and gold are available for every timed event, giving 54 medal tiers across 18 events.
- **Personal-best ghost** records a Gate Run of up to ten minutes when you beat your record. On the next attempt, the turquoise rider appears when your lines separate. A negative split means you are ahead. G toggles the ghost.
- **Lines** count base points times the multiplier. Link tricks before the yellow bar expires. A manual keeps a line open. Balance with small left and right inputs. Roll out on all four wheels to bank the points. Bailing drops your unbanked line. Switching parks or resetting abandons any open line.

## Keyboard

The letter controls follow physical positions on a US QWERTY keyboard. F1 shows the trick book.

| Keys | Action |
| --- | --- |
| W / S | Push / brake. Keep holding the brake after stopping to turn around. |
| A / D | Carve, steer lightly in the air or correct balance. |
| Arrow keys | Alternate riding controls and menu navigation. |
| Space | Hold to load, release to ollie. A longer hold gives you more height. |
| J / K | Kickflip / heelflip. |
| L / I | Pop shuvit / tre flip. |
| Z / X | Varial flip / inward heel. |
| N / M | Impossible / double flip. |
| Q / E | Spin in either direction. Release to help line up the landing. |
| U | Hold in the air for an Indy grab. |
| F | Hold to grind. Approach along the rail. Lean left at contact for a boardslide, right for a nosegrind, or stay centered for a 50-50. |
| C / V | Manual / nose manual. |
| Shift | Powerslide. Combine with steering for a fast turn. |
| B / R | Set a free-skate marker / return to it, or restart a timed event. |
| Tab / 1–9 | City map / choose a spot while the map is open. |
| Y / mouse | Cycle chase cameras / look around. |
| T | Cycle daylight, sunset and night. |
| P | Replay up to the last 14 seconds. Space pauses, left/right seek, up/down adjust speed, mouse orbits. |
| O | Photo mode. Move the mouse to orbit and scroll to zoom. |
| H / F12 | Toggle interface / save a clean BMP screenshot. |
| Esc | Pause, leave a tool, or go back. |
| F2 / F3 / F4 | Riding tips / graphics preset / frame statistics. |

Tap a flip key for an automatic pop, or hold Space, choose the flip, and release. You can also flick during a jump when there is enough airtime left. Small rails have an approach assist. For higher rails, ollie first and hold F while descending. A flip key or ollie pops you out of a grind.

## Controller

SDL-compatible controllers use Xbox-style labels. RT pushes, LT brakes, left stick steers, right stick orbits, A loads and releases an ollie, Y grinds, B slides on the ground or heelflips in the air. LB and RB spin. Right-stick click grabs. X kickflips, or combine it with left, right, up or down for shuvit, tre flip, varial or inward heel. D-pad up and down control manuals, left sets a marker and right retries. Left-stick click switches camera. View opens the map and Start pauses. Some advanced controls need the keyboard.

## Saves and scope

Settings, records, ghosts and photos are local. On Windows look in %APPDATA%\Sunbreak\Freewheel. On Linux the default is ~/.local/share/Sunbreak/Freewheel. Photos are named Coast followed by a timestamp. The game auto-saves awards and timed records, periodically saves riding statistics, and saves when you quit.

The city has 49 blocks and five districts. Building interiors and the distant waterfront scenery are outside the playable area. Traffic follows twelve fixed avenue routes, with signals, stopping distances and perimeter turns. Pedestrians and spectators react to nearby skating. The replay stores player poses and camera movement. Traffic uses its own recent history. Effects, gates and one-shot sounds are not replayed exactly. The three lighting presets are selected manually.

## Credits

The original instrumental loop, street ambience, wheels, grind and board impact recordings were generated with Sound, edited and mixed for this game. SDL2 handles windows, input and audio. The OpenGL function loader is glad. Text uses stb_truetype, Barlow Condensed and Inter. Third-party notices are included in the distribution.
