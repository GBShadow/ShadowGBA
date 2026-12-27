#include "hle_bios.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static int      g_hle_active = 0;
static uint32_t g_unimpl_bitmap[8];

static void put_u32_le(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)(v & 0xFFu);
  p[1] = (uint8_t)((v >> 8) & 0xFFu);
  p[2] = (uint8_t)((v >> 16) & 0xFFu);
  p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

void hle_bios_init(int active)
{
  g_hle_active = active ? 1 : 0;
  memset(g_unimpl_bitmap, 0, sizeof(g_unimpl_bitmap));
}

void hle_bios_reset(void)
{
  memset(g_unimpl_bitmap, 0, sizeof(g_unimpl_bitmap));
}

int hle_bios_is_active(void)
{
  return g_hle_active;
}

int hle_bios_was_unimpl_logged(uint8_t swi_num)
{
  return (g_unimpl_bitmap[swi_num >> 5] & (1u << (swi_num & 31u))) ? 1 : 0;
}

void hle_bios_install_vectors(uint8_t *bios_rom, size_t size)
{
  if (!bios_rom || size < 0x100u)
    return;

  memset(bios_rom, 0, size);

  /* Clean-room minimal ARM vectors according to GBATEK:
   * 0x00: Reset      -> b 0x000000C0
   * 0x08: SWI        -> movs pc, lr (fallback stub; CPU hook intercepts directly)
   * 0x18: IRQ        -> b 0x000000D0
   */
  put_u32_le(bios_rom + 0x00, 0xEA00002Eu); /* b 0xC0 */
  put_u32_le(bios_rom + 0x08, 0xE1B0F00Eu); /* movs pc, lr */
  put_u32_le(bios_rom + 0x18, 0xEA00002Cu); /* b 0xD0 */

  /* 0xC0: jump to cartridge entry point 0x08000000 */
  put_u32_le(bios_rom + 0xC0, 0xE3A00302u); /* mov r0, #0x08000000 */
  put_u32_le(bios_rom + 0xC4, 0xE12FFF10u); /* bx r0 */

  /* 0xD0: minimal IRQ handler calling [0x03007FFC] and returning via subs pc,lr,#4 */
  put_u32_le(bios_rom + 0xD0, 0xE92D500Fu); /* stmdb sp!, {r0-r3, r12, lr} */
  put_u32_le(bios_rom + 0xD4, 0xE3A00301u); /* mov r0, #0x04000000 */
  put_u32_le(bios_rom + 0xD8, 0xE28FE000u); /* add lr, pc, #0 (0xE0) */
  put_u32_le(bios_rom + 0xDC, 0xE510F004u); /* ldr pc, [r0, #-4] (0x03FFFFFC) */
  put_u32_le(bios_rom + 0xE0, 0xE8BD500Fu); /* ldmia sp!, {r0-r3, r12, lr} */
  put_u32_le(bios_rom + 0xE4, 0xE25EF004u); /* subs pc, lr, #4 */
}

static void swi_div(int32_t num, int32_t den, uint32_t regs[16])
{
  int32_t q, r;
  if (den == 0)
  {
    q = (num >= 0) ? 1 : -1;
    r = num;
  }
  else if (num == (int32_t)0x80000000u && den == -1)
  {
    q = (int32_t)0x80000000u;
    r = 0;
  }
  else
  {
    q = num / den;
    r = num % den;
  }
  regs[0] = (uint32_t)q;
  regs[1] = (uint32_t)r;
  regs[3] = (uint32_t)(q < 0 ? -(int64_t)q : (int64_t)q);
}

static uint32_t swi_sqrt(uint32_t n)
{
  uint32_t res = 0;
  uint32_t bit = 1u << 30;
  while (bit > n)
    bit >>= 2;
  while (bit != 0)
  {
    if (n >= res + bit)
    {
      n -= res + bit;
      res = (res >> 1) + bit;
    }
    else
    {
      res >>= 1;
    }
    bit >>= 2;
  }
  return res;
}

static int16_t swi_arctan(int32_t tan_val)
{
  double rad = atan((double)tan_val / 16384.0);
  int32_t a = (int32_t)(rad * 32768.0 / 3.14159265358979323846);
  if (a > 0x7FFF) a = 0x7FFF;
  if (a < -0x8000) a = -0x8000;
  return (int16_t)a;
}

static uint16_t swi_arctan2(int32_t x, int32_t y)
{
  if (x == 0 && y == 0) return 0u;
  double rad = atan2((double)y, (double)x);
  int32_t a = (int32_t)(rad * 32768.0 / 3.14159265358979323846);
  return (uint16_t)(a & 0xFFFF);
}

static void swi_cpuset(uint32_t src, uint32_t dst, uint32_t cnt, const BiosMemOps *mem)
{
  uint32_t count = cnt & 0x1FFFFFu;
  int fill = (cnt & (1u << 24)) != 0u;
  int is32 = (cnt & (1u << 26)) != 0u;
  uint32_t i;

  if (count > 0x20000u)
    count = 0x20000u;

  if (is32)
  {
    uint32_t val = fill ? mem->read32(mem->ctx, src) : 0u;
    for (i = 0; i < count; i++)
    {
      mem->write32(mem->ctx, dst + (i * 4u), fill ? val : mem->read32(mem->ctx, src + (i * 4u)));
    }
  }
  else
  {
    uint16_t val = fill ? mem->read16(mem->ctx, src) : 0u;
    for (i = 0; i < count; i++)
    {
      mem->write16(mem->ctx, dst + (i * 2u), fill ? val : mem->read16(mem->ctx, src + (i * 2u)));
    }
  }
}

static void swi_cpufastset(uint32_t src, uint32_t dst, uint32_t cnt, const BiosMemOps *mem)
{
  uint32_t words = (cnt & 0x1FFFFFu);
  int fill = (cnt & (1u << 24)) != 0u;
  uint32_t val, i;

  /* Round up to multiple of 8 words per GBATEK */
  words = (words + 7u) & ~7u;
  if (words > 0x20000u)
    words = 0x20000u;

  val = fill ? mem->read32(mem->ctx, src) : 0u;
  for (i = 0; i < words; i++)
  {
    mem->write32(mem->ctx, dst + (i * 4u), fill ? val : mem->read32(mem->ctx, src + (i * 4u)));
  }
}

static void swi_bitunpack(uint32_t src, uint32_t dst, uint32_t info, const BiosMemOps *mem)
{
  uint16_t src_len = mem->read16(mem->ctx, info);
  uint8_t src_bpp = mem->read8(mem->ctx, info + 2u);
  uint8_t dst_bpp = mem->read8(mem->ctx, info + 3u);
  uint32_t offset_raw = mem->read32(mem->ctx, info + 4u);
  uint32_t offset = offset_raw & 0x7FFFFFFFu;
  int zero_flag = (offset_raw & 0x80000000u) != 0u;
  uint32_t out_word = 0u;
  int out_bits = 0;
  uint32_t i;

  if (src_bpp == 0 || dst_bpp == 0 || src_len == 0u)
    return;

  uint32_t src_mask = (src_bpp >= 32) ? 0xFFFFFFFFu : ((1u << src_bpp) - 1u);
  for (i = 0; i < src_len; i++)
  {
    uint8_t b = mem->read8(mem->ctx, src + i);
    int bit;
    for (bit = 0; bit < 8; bit += src_bpp)
    {
      uint32_t val = (uint32_t)(b >> bit) & src_mask;
      if (val != 0u || zero_flag)
        val += offset;
      out_word |= (val << out_bits);
      out_bits += dst_bpp;
      if (out_bits >= 32)
      {
        mem->write32(mem->ctx, dst, out_word);
        dst += 4u;
        out_word = 0u;
        out_bits = 0;
      }
    }
  }
}

static void swi_lz77(uint32_t src, uint32_t dst, int vram16, const BiosMemOps *mem)
{
  uint32_t header = mem->read32(mem->ctx, src);
  uint32_t len = header >> 8;
  uint32_t produced = 0u;
  uint32_t pos = src + 4u;
  uint16_t vram_buf = 0u;

  if ((header & 0xFFu) != 0x10u || len == 0u || len > 0x40000u)
    return;

  while (produced < len)
  {
    uint8_t flags = mem->read8(mem->ctx, pos++);
    int bit;
    for (bit = 7; bit >= 0 && produced < len; bit--)
    {
      if ((flags & (1u << bit)) == 0u)
      {
        uint8_t b = mem->read8(mem->ctx, pos++);
        if (vram16)
        {
          if ((produced & 1u) == 0u)
            vram_buf = b;
          else
            mem->write16(mem->ctx, dst + produced - 1u, (uint16_t)(vram_buf | ((uint16_t)b << 8)));
        }
        else
        {
          mem->write8(mem->ctx, dst + produced, b);
        }
        produced++;
      }
      else
      {
        uint8_t b1 = mem->read8(mem->ctx, pos++);
        uint8_t b2 = mem->read8(mem->ctx, pos++);
        uint32_t count = (uint32_t)(b1 >> 4) + 3u;
        uint32_t disp = ((((uint32_t)b1 & 0x0Fu) << 8) | (uint32_t)b2) + 1u;
        uint32_t k;
        for (k = 0; k < count && produced < len; k++)
        {
          uint8_t b = (produced >= disp) ? mem->read8(mem->ctx, dst + produced - disp) : 0u;
          if (vram16)
          {
            if ((produced & 1u) == 0u)
              vram_buf = b;
            else
              mem->write16(mem->ctx, dst + produced - 1u, (uint16_t)(vram_buf | ((uint16_t)b << 8)));
          }
          else
          {
            mem->write8(mem->ctx, dst + produced, b);
          }
          produced++;
        }
      }
    }
  }
}

static void swi_rl(uint32_t src, uint32_t dst, int vram16, const BiosMemOps *mem)
{
  uint32_t header = mem->read32(mem->ctx, src);
  uint32_t len = header >> 8;
  uint32_t produced = 0u;
  uint32_t pos = src + 4u;
  uint16_t vram_buf = 0u;

  if ((header & 0xFFu) != 0x30u || len == 0u || len > 0x40000u)
    return;

  while (produced < len)
  {
    uint8_t flag = mem->read8(mem->ctx, pos++);
    if ((flag & 0x80u) != 0u)
    {
      uint32_t count = (uint32_t)(flag & 0x7Fu) + 3u;
      uint8_t b = mem->read8(mem->ctx, pos++);
      uint32_t k;
      for (k = 0; k < count && produced < len; k++)
      {
        if (vram16)
        {
          if ((produced & 1u) == 0u)
            vram_buf = b;
          else
            mem->write16(mem->ctx, dst + produced - 1u, (uint16_t)(vram_buf | ((uint16_t)b << 8)));
        }
        else
        {
          mem->write8(mem->ctx, dst + produced, b);
        }
        produced++;
      }
    }
    else
    {
      uint32_t count = (uint32_t)(flag & 0x7Fu) + 1u;
      uint32_t k;
      for (k = 0; k < count && produced < len; k++)
      {
        uint8_t b = mem->read8(mem->ctx, pos++);
        if (vram16)
        {
          if ((produced & 1u) == 0u)
            vram_buf = b;
          else
            mem->write16(mem->ctx, dst + produced - 1u, (uint16_t)(vram_buf | ((uint16_t)b << 8)));
        }
        else
        {
          mem->write8(mem->ctx, dst + produced, b);
        }
        produced++;
      }
    }
  }
}

static void swi_bg_affine(uint32_t src, uint32_t dst, uint32_t count, const BiosMemOps *mem)
{
  uint32_t i;
  for (i = 0; i < count && i < 64u; i++)
  {
    int32_t ox = (int32_t)mem->read32(mem->ctx, src);
    int32_t oy = (int32_t)mem->read32(mem->ctx, src + 4u);
    int16_t cx = (int16_t)mem->read16(mem->ctx, src + 8u);
    int16_t cy = (int16_t)mem->read16(mem->ctx, src + 10u);
    int16_t sx = (int16_t)mem->read16(mem->ctx, src + 12u);
    int16_t sy = (int16_t)mem->read16(mem->ctx, src + 14u);
    uint16_t angle = mem->read16(mem->ctx, src + 16u);
    double rad = ((double)angle * 2.0 * 3.14159265358979323846) / 65536.0;
    int16_t pa = (int16_t)(cos(rad) * (double)sx);
    int16_t pb = (int16_t)(-sin(rad) * (double)sx);
    int16_t pc = (int16_t)(sin(rad) * (double)sy);
    int16_t pd = (int16_t)(cos(rad) * (double)sy);
    int32_t dx = ox - ((int32_t)pa * cx + (int32_t)pb * cy);
    int32_t dy = oy - ((int32_t)pc * cx + (int32_t)pd * cy);

    mem->write16(mem->ctx, dst,      (uint16_t)pa);
    mem->write16(mem->ctx, dst + 2u, (uint16_t)pb);
    mem->write16(mem->ctx, dst + 4u, (uint16_t)pc);
    mem->write16(mem->ctx, dst + 6u, (uint16_t)pd);
    mem->write32(mem->ctx, dst + 8u, (uint32_t)dx);
    mem->write32(mem->ctx, dst + 12u,(uint32_t)dy);
    src += 20u;
    dst += 16u;
  }
}

static void swi_obj_affine(uint32_t src, uint32_t dst, uint32_t count, uint32_t stride,
                           const BiosMemOps *mem)
{
  uint32_t i;
  for (i = 0; i < count && i < 64u; i++)
  {
    int16_t sx = (int16_t)mem->read16(mem->ctx, src);
    int16_t sy = (int16_t)mem->read16(mem->ctx, src + 2u);
    uint16_t angle = mem->read16(mem->ctx, src + 4u);
    double rad = ((double)angle * 2.0 * 3.14159265358979323846) / 65536.0;
    int16_t pa = (int16_t)(cos(rad) * (double)sx);
    int16_t pb = (int16_t)(-sin(rad) * (double)sx);
    int16_t pc = (int16_t)(sin(rad) * (double)sy);
    int16_t pd = (int16_t)(cos(rad) * (double)sy);

    mem->write16(mem->ctx, dst,              (uint16_t)pa);
    mem->write16(mem->ctx, dst + stride,     (uint16_t)pb);
    mem->write16(mem->ctx, dst + stride * 2, (uint16_t)pc);
    mem->write16(mem->ctx, dst + stride * 3, (uint16_t)pd);
    src += 8u;
    dst += stride * 4u;
  }
}

int hle_bios_dispatch_swi(uint8_t swi_num, uint32_t regs[16], const BiosMemOps *mem)
{
  if (!regs || !mem)
    return -1;

  switch (swi_num)
  {
    case 0x00: /* SoftReset */
      if (mem->on_soft_reset) mem->on_soft_reset(mem->ctx);
      return 0;
    case 0x01: /* RegisterRamReset */
      if (mem->on_ram_reset) mem->on_ram_reset(mem->ctx, regs[0]);
      return 0;
    case 0x02: /* Halt */
      if (mem->on_halt) mem->on_halt(mem->ctx, 0x3FFFu, 0);
      return 0;
    case 0x04: /* IntrWait */
      if (mem->on_halt) mem->on_halt(mem->ctx, regs[1], (int)(regs[0] & 1u));
      return 0;
    case 0x05: /* VBlankIntrWait */
      if (mem->on_halt) mem->on_halt(mem->ctx, 0x0001u, 1);
      return 0;
    case 0x06: /* Div */
      swi_div((int32_t)regs[0], (int32_t)regs[1], regs);
      return 0;
    case 0x07: /* DivArm */
      swi_div((int32_t)regs[1], (int32_t)regs[0], regs);
      return 0;
    case 0x08: /* Sqrt */
      regs[0] = swi_sqrt(regs[0]);
      return 0;
    case 0x09: /* ArcTan */
      regs[0] = (uint32_t)(int32_t)swi_arctan((int32_t)regs[0]);
      return 0;
    case 0x0A: /* ArcTan2 */
      regs[0] = (uint32_t)swi_arctan2((int32_t)regs[0], (int32_t)regs[1]);
      return 0;
    case 0x0B: /* CpuSet */
      swi_cpuset(regs[0], regs[1], regs[2], mem);
      return 0;
    case 0x0C: /* CpuFastSet */
      swi_cpufastset(regs[0], regs[1], regs[2], mem);
      return 0;
    case 0x0E: /* BgAffineSet */
      swi_bg_affine(regs[0], regs[1], regs[2], mem);
      return 0;
    case 0x0F: /* ObjAffineSet */
      swi_obj_affine(regs[0], regs[1], regs[2], regs[3], mem);
      return 0;
    case 0x10: /* BitUnPack */
      swi_bitunpack(regs[0], regs[1], regs[2], mem);
      return 0;
    case 0x11: /* LZ77UnCompWram */
      swi_lz77(regs[0], regs[1], 0, mem);
      return 0;
    case 0x12: /* LZ77UnCompVram */
      swi_lz77(regs[0], regs[1], 1, mem);
      return 0;
    case 0x14: /* RLUnCompWram */
      swi_rl(regs[0], regs[1], 0, mem);
      return 0;
    case 0x15: /* RLUnCompVram */
      swi_rl(regs[0], regs[1], 1, mem);
      return 0;
    default:
    {
      uint32_t mask = 1u << (swi_num & 31u);
      if ((g_unimpl_bitmap[swi_num >> 5] & mask) == 0u)
      {
        g_unimpl_bitmap[swi_num >> 5] |= mask;
        if (mem->on_unimpl_swi)
          mem->on_unimpl_swi(mem->ctx, swi_num, regs[15]);
      }
      return -1;
    }
  }
}
