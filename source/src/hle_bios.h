#ifndef HLE_BIOS_H
#define HLE_BIOS_H

#include <stddef.h>
#include <stdint.h>

#define BIOS_MODE_AUTO     (0)
#define BIOS_MODE_EXTERNAL (1)
#define BIOS_MODE_HLE      (2)

#define GBA_BIOS_SIZE      (0x4000u)

typedef struct
{
  void *ctx;
  uint8_t  (*read8)(void *ctx, uint32_t addr);
  uint16_t (*read16)(void *ctx, uint32_t addr);
  uint32_t (*read32)(void *ctx, uint32_t addr);
  void     (*write8)(void *ctx, uint32_t addr, uint8_t val);
  void     (*write16)(void *ctx, uint32_t addr, uint16_t val);
  void     (*write32)(void *ctx, uint32_t addr, uint32_t val);
  void     (*on_halt)(void *ctx, uint32_t irq_mask, int discard_old);
  void     (*on_soft_reset)(void *ctx);
  void     (*on_ram_reset)(void *ctx, uint32_t flags);
  void     (*on_unimpl_swi)(void *ctx, uint8_t swi_num, uint32_t pc);
} BiosMemOps;

void hle_bios_init(int active);
void hle_bios_reset(void);
int  hle_bios_is_active(void);
void hle_bios_install_vectors(uint8_t *bios_rom, size_t size);
int  hle_bios_dispatch_swi(uint8_t swi_num, uint32_t regs[16], const BiosMemOps *mem);
int  hle_bios_was_unimpl_logged(uint8_t swi_num);

#endif /* HLE_BIOS_H */
