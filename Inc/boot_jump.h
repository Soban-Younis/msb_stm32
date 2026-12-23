#ifndef BOOT_JUMP_H
#define BOOT_JUMP_H

#include <stdint.h>
#include "boot_config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Jump to application in the given slot (SLOT_A or SLOT_B).
 * Validates vector table before jumping.
 * Returns 0 on success (never returns in practice), -1 on invalid slot/image. */
int boot_jump_to_slot(uint8_t slot);

/* Raw jump to an absolute application base address. */
int boot_jump_to_addr(uint32_t app_base);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_JUMP_H */