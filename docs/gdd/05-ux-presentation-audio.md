# 05 — UX, Presentation & Audio

## 1. Display & Palette (`docs/art-manifest.md`, ADR-0003)

- **Resolution:** Fixed **240×136** software-rendered pixel art.
- **Palette:** Custom 30-color dark-fantasy ramp (`palette.png`, indices `2..31`; index `0` = transparent color key, index `1` = font channel).
- **Canonical Stat & Effect Colors:** Every stat (`HP`, `MP`, `ATK`, `MAG`, `DEF`, `RES`, `SPD`, `CRIT`) and status effect (`shield`, `burn`, `poison`, `bleed`) uses consistent ramp-snapped colors across all screens.

---

## 2. Deterministic Presentation FX (`rg_ui_fx.h`, ADR-0008)

All UI animations are **frame-stamped integer functions** (`rg_fx_ramp`, `rg_fx_ease_out`, `rg_fx_blink`, `rg_fx_breath`, `rg_fx_approach`) driven on the update path and read-only in `rg_ui_draw.c`:
- Sliding selection cursors and screen curtain transitions
- Draining HP/MP gauges with chip trail
- Floating damage numbers and dither impact flashes
- **Hard Rule:** Presentation FX never mutate gameplay state and never reach `riv->outcard`.

---

## 3. Tactical Readability Priorities (240×136)

To support the GDD's mechanics within 240×136 pixels without clutter:
1. **Shop Freeze / Lock Indicator:** Clear visual badge/border on frozen offer slots.
2. **Positional & Conditional Skill Tooltips:** Clearly show slot-based conditions/bonuses when inspecting or reordering skills in the rotation.
3. **Combat Signifiers:** Distinct visual feedback for **Critical Hits**, **MP-0 Fatigue** warning/ticks, and **10th-Win Boss Climax** framing.
4. **Dark-Fantasy Art & Equipment Polish:** Complete the dark-fantasy art re-quantisation in `src/ui` (Roadmap Phase 4) and render distinct armor `art_index` sprites instead of placeholder icons.

---

## 4. Audio (`rg_audio.h`, `rg_music.h`)

- **SFX:** Deterministic `riv_waveform` cues triggered by state transitions (36+ events including `RG_SFX_HIT_CRIT`, `RG_SFX_MERGE`, `RG_SFX_BLOCK`, `RG_SFX_LOW_HP`).
- **Music & Options:** Looping chiptune soundtrack with volume/mute controls in `rg_ui_options`.
