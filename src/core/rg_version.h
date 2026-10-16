#ifndef RG_VERSION_H
#define RG_VERSION_H

/*
 * Central identity and version of the RAVENGROUNDS cartridge.
 *
 * This module is part of the pure `src/core` layer: it must not include
 * `riv.h` and must stay testable on the host (see docs/architecture.md).
 */

#define RG_GAME_NAME "ravengrounds"
#define RG_VERSION "0.1.0"

/* Returns the semantic version string, e.g. "0.1.0". */
const char *rg_version_string(void);

#endif /* RG_VERSION_H */
