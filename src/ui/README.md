# Presentation lives here (Phase 4).

Draws with libriv; reads state and emits player intents. See docs/architecture.md
and ADR-0007.

`src/ui` is split in two:

- **Pure presentation kernel** (`rg_ui_*.c/.h`): screen state, navigation,
  layout maths and text formatting. **Never includes `<riv.h>`** — it is
  compiled into the native test suite (`tests/test_ui_*.c`).
- **Renderer** (`rg_ui_draw.c`): the only UI file that includes `<riv.h>`. It
  turns the kernel's state into `riv_draw_*` calls and holds no game logic.

The application controller that wires the kernel and the renderer to a run lives
in `src/riv`.
