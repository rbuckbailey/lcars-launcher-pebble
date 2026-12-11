# LCARS Console

Standalone Starfleet-themed Pebble touch & button launcher watchapp built with Pebble SDK 4.44 (`manifestVersion: 2`).

## Highlights
- **Dual Aesthetics:**
  - **Round (`gabbro` — Pebble Round 2):** DS9 / Cardassian (Terok Nor) curved arcs, circular pods, and animated **Circle → Curved Radial Arc-Pill** submenus with polar touch hit-testing.
  - **Square / Rect (`emery` — Pebble Time 2, `flint` — Pebble 2 Duo):** Classic TNG/VOY **LCARS** elbow frame, right-aligned capsule pills, left-rail BACK slot, and animated **Circle → Horizontal Sliding Pill** submenus.
- **9 Quick Launch Profiles:** Detects which Quick Launch trigger (`Default`, `Tap UP`, `Tap DOWN`, `Hold UP`, `Hold SELECT`, `Hold DOWN`, `Hold BACK`, `UP+DOWN`, `BACK+UP`) launched the app natively offline and presents a unique menu per key.
- **Zero-Default In-App Assignment & Editing:**
  - Starts completely unassigned when fresh (with a **Clear All Assignments** maintenance button in Settings).
  - Press or tap any unassigned button/chord to open the on-watch **Assign Picker** (`+ Submenu Circle`, live synced installed apps, and built-in system apps/shortcuts).
  - Long-press any on-screen button or submenu item to edit or **Clear** its assignment directly on the watch.
- **Release-Based Chording & Optional BACK Chords:**
  - Single-button actions fire on release so 2-button chords (`UP+DOWN`, `UP+SELECT`, `SELECT+DOWN`) always trigger cleanly.
  - Right-side chords render as left-flowing flowchart pills (hidden when unassigned unless **Show unassigned chords** is enabled).
  - Optional **Add Back Chords** toggle enables `BACK+UP`, `BACK+SELECT`, and `BACK+DOWN` with a hybrid layout (compact spine/rim micro-indicators at rest + live full-width **`B+` Shift Layer** while holding `BACK` or toggling `B+`).
  - Auto-exit countdown activates when `BACK` is assigned (or via **Always auto-exit**), with double-click `BACK` exit and automatic pause while Settings is open.
- **Rich Icon Pipeline (up to 16 custom icons):**
  - Permission-aware store icon lookup across both the **Pebble App Store** and **Rebble App Store**.
  - **Monochrome Emoji Icons** (Solid & Detail 1-bit styles) auto-tinted to match any LCARS/DS9 pill or circle.
  - Custom image upload (`Import Icon…`) plus 20 bundled LCARS/system vector icons.

## Build & Run
```sh
pebble build
pebble install --emulator gabbro   # Round DS9/Cardassian layout
pebble install --emulator emery    # Square TNG LCARS color layout
pebble install --emulator flint    # Square TNG LCARS monochrome layout
```
