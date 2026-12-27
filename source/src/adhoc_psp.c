#include "adhoc_psp.h"
#include "adhoc_link.h"
#include "adhoc_log.h"

#include <stdio.h>
#include <string.h>

#ifdef __PSP__
#include <psptypes.h>
#include <pspnet.h>
#include <pspnet_adhoc.h>
#include <pspnet_adhocctl.h>
#include <psputility_netmodules.h>
#include <pspwlan.h>
#include <psprtc.h>
#include <pspkernel.h>

#define ADHOC_PDP_PORT         (0x0309u)
#define ADHOC_PDP_BUFSIZE      (0x0400u)
#define ADHOC_WOULD_BLOCK_1    ((int32_t)0x80410709u)
#define ADHOC_WOULD_BLOCK_2    ((int32_t)0x80410002u)
#define ADHOC_MOD_ALREADY_LOAD ((int32_t)0x80110802u)
#define ADHOC_CTL_BUSY         ((int32_t)0x80410B10u)
#define ADHOC_CTL_CONNECTED    (1)
#define ADHOC_CTL_SCANNING     (2)
#define ADHOC_CTL_GAMEMODE     (3)
#define ADHOC_PRODUCT_ID       "ULUS99999"

/* Provided by memory.c */
extern void adhoc_memory_on_multi_complete(uint16_t multi0, uint16_t multi1,
                                           uint16_t multi2, uint16_t multi3,
                                           uint16_t new_siocnt, int raise_irq);
extern void adhoc_memory_on_sio32_complete(uint32_t data32,
                                           uint16_t new_siocnt, int raise_irq);

typedef struct
{
  int           stage_mod_common;
  int           stage_mod_adhoc;
  int           stage_net;
  int           stage_adhoc;
  int           stage_adhocctl;
  int           stage_group;
  int           pdp_id;
  int           is_host;
  int           join_issued;
  int           has_peer;
  uint32_t      scan_poll_div;
  char          room_code[ADHOC_ROOM_CODE_MAX + 1];
  unsigned char my_mac[6];
  unsigned char peer_mac[6];
  uint64_t      rtc_freq;
} PspAdhocState;

static PspAdhocState g_psp = { 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, {0}, {0}, {0}, 0 };

static uint32_t psp_now_ms(void *ctx)
{
  u64 tick = 0;
  PspAdhocState *st = (PspAdhocState *)ctx;
  if (st->rtc_freq == 0)
    st->rtc_freq = sceRtcGetTickResolution();
  sceRtcGetCurrentTick(&tick);
  if (st->rtc_freq == 0)
    return 0u;
  return (uint32_t)((tick * 1000ULL) / st->rtc_freq);
}

static void format_mac(const unsigned char mac[6], char *out, uint32_t max_len)
{
  snprintf(out, max_len, "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

static int ensure_pdp_socket(PspAdhocState *st)
{
  int ret;
  if (st->pdp_id >= 0)
    return 0;
  ret = sceNetAdhocPdpCreate(st->my_mac, ADHOC_PDP_PORT, ADHOC_PDP_BUFSIZE, 0);
  if (ret < 0)
  {
    adhoc_log_sce_error("sceNetAdhocPdpCreate", st->is_host ? "HOST" : "JOIN", ret);
    return ret;
  }
  st->pdp_id = ret;
  adhoc_log_write(ADHOC_SEV_INF, "PSP", st->is_host ? "HOST" : "JOIN",
                  "PDP created id=%d port=0x%04X", st->pdp_id, ADHOC_PDP_PORT);
  return 0;
}

static void psp_shutdown(void *ctx)
{
  PspAdhocState *st = (PspAdhocState *)ctx;
  if (st->pdp_id >= 0)
  {
    int r = sceNetAdhocPdpDelete(st->pdp_id, 0);
    if (r < 0) adhoc_log_sce_error("sceNetAdhocPdpDelete", "DISC", r);
    st->pdp_id = -1;
  }
  if (st->stage_group)
  {
    int r = sceNetAdhocctlDisconnect();
    if (r < 0) adhoc_log_sce_error("sceNetAdhocctlDisconnect", "DISC", r);
    st->stage_group = 0;
  }
  if (st->stage_adhocctl)
  {
    int r = sceNetAdhocctlTerm();
    if (r < 0) adhoc_log_sce_error("sceNetAdhocctlTerm", "DISC", r);
    st->stage_adhocctl = 0;
  }
  if (st->stage_adhoc)
  {
    int r = sceNetAdhocTerm();
    if (r < 0) adhoc_log_sce_error("sceNetAdhocTerm", "DISC", r);
    st->stage_adhoc = 0;
  }
  if (st->stage_net)
  {
    int r = sceNetTerm();
    if (r < 0) adhoc_log_sce_error("sceNetTerm", "DISC", r);
    st->stage_net = 0;
  }
  if (st->stage_mod_adhoc)
  {
    sceUtilityUnloadNetModule(PSP_NET_MODULE_ADHOC);
    st->stage_mod_adhoc = 0;
  }
  if (st->stage_mod_common)
  {
    sceUtilityUnloadNetModule(PSP_NET_MODULE_COMMON);
    st->stage_mod_common = 0;
  }
  st->has_peer = 0;
  st->join_issued = 0;
  memset(st->peer_mac, 0, sizeof(st->peer_mac));
}

static int psp_init(void *ctx, const char *room_code, int is_host)
{
  PspAdhocState *st = (PspAdhocState *)ctx;
  struct productStruct product;
  char mac_str[24];
  int ret;

  st->is_host = is_host ? 1 : 0;
  st->join_issued = 0;
  st->has_peer = 0;
  st->scan_poll_div = 0;
  st->pdp_id = -1;
  memcpy(st->room_code, room_code, ADHOC_ROOM_CODE_MAX + 1);

  if (sceWlanGetSwitchState() == 0)
  {
    adhoc_log_sce_error("sceWlanGetSwitchState(OFF)", "INIT", (int32_t)0x80410101u);
    return (int)0x80410101u;
  }

  ret = sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
  if (ret < 0 && ret != ADHOC_MOD_ALREADY_LOAD)
  {
    adhoc_log_sce_error("sceUtilityLoadNetModule(COMMON)", "INIT", ret);
    return ret;
  }
  st->stage_mod_common = (ret == 0);
  if (ret == ADHOC_MOD_ALREADY_LOAD)
    adhoc_log_write(ADHOC_SEV_WRN, "PSP", "INIT", "COMMON net module already loaded");

  ret = sceUtilityLoadNetModule(PSP_NET_MODULE_ADHOC);
  if (ret < 0 && ret != ADHOC_MOD_ALREADY_LOAD)
  {
    adhoc_log_sce_error("sceUtilityLoadNetModule(ADHOC)", "INIT", ret);
    psp_shutdown(ctx);
    return ret;
  }
  st->stage_mod_adhoc = (ret == 0);
  if (ret == ADHOC_MOD_ALREADY_LOAD)
    adhoc_log_write(ADHOC_SEV_WRN, "PSP", "INIT", "ADHOC net module already loaded");

  ret = sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024);
  if (ret < 0)
  {
    adhoc_log_sce_error("sceNetInit", "INIT", ret);
    psp_shutdown(ctx);
    return ret;
  }
  st->stage_net = 1;

  ret = sceNetAdhocInit();
  if (ret < 0)
  {
    adhoc_log_sce_error("sceNetAdhocInit", "INIT", ret);
    psp_shutdown(ctx);
    return ret;
  }
  st->stage_adhoc = 1;

  memset(&product, 0, sizeof(product));
  product.unknown = 0;
  memcpy(product.product, ADHOC_PRODUCT_ID, 9);

  ret = sceNetAdhocctlInit(0x2000, 0x20, &product);
  if (ret < 0)
  {
    adhoc_log_sce_error("sceNetAdhocctlInit", "INIT", ret);
    psp_shutdown(ctx);
    return ret;
  }
  st->stage_adhocctl = 1;

  ret = sceWlanGetEtherAddr(st->my_mac);
  if (ret < 0)
  {
    adhoc_log_write(ADHOC_SEV_WRN, "PSP", "INIT",
                    "sceWlanGetEtherAddr failed ret=0x%08X, trying sceNetGetLocalEtherAddr",
                    (unsigned int)ret);
    ret = sceNetGetLocalEtherAddr(st->my_mac);
    if (ret < 0)
    {
      adhoc_log_sce_error("sceNetGetLocalEtherAddr", "INIT", ret);
      psp_shutdown(ctx);
      return ret;
    }
  }
  format_mac(st->my_mac, mac_str, sizeof(mac_str));
  adhoc_log_write(ADHOC_SEV_INF, "PSP", "INIT",
                  "local MAC=%s room=%s role=%s",
                  mac_str, st->room_code, is_host ? "HOST" : "JOIN");

  if (is_host)
  {
    ret = sceNetAdhocctlCreate(st->room_code);
    if (ret < 0)
    {
      adhoc_log_sce_error("sceNetAdhocctlCreate", "HOST", ret);
      psp_shutdown(ctx);
      return ret;
    }
    st->stage_group = 1;
  }
  else
  {
    ret = sceNetAdhocctlScan();
    if (ret < 0)
    {
      adhoc_log_sce_error("sceNetAdhocctlScan", "SCAN", ret);
      psp_shutdown(ctx);
      return ret;
    }
  }

  return 0;
}

static int find_first_peer(PspAdhocState *st)
{
  SceNetAdhocctlPeerInfo peers[4];
  int len = (int)sizeof(peers);
  int ret;
  SceNetAdhocctlPeerInfo *p;

  memset(peers, 0, sizeof(peers));
  ret = sceNetAdhocctlGetPeerList(&len, peers);
  if (ret < 0 || len <= 0)
    return 0;

  for (p = peers; p != NULL; p = p->next)
  {
    if (memcmp(p->mac, st->my_mac, 6) != 0)
    {
      char mac_str[24];
      memcpy(st->peer_mac, p->mac, 6);
      st->has_peer = 1;
      format_mac(st->peer_mac, mac_str, sizeof(mac_str));
      adhoc_log_write(ADHOC_SEV_INF, "PSP", st->is_host ? "HOST" : "JOIN",
                      "peer found MAC=%s nick=%s", mac_str, p->nickname);
      return 1;
    }
  }
  return 0;
}

static int psp_poll_peer(void *ctx)
{
  PspAdhocState *st = (PspAdhocState *)ctx;
  int ctl_state = 0;
  int ret;

  ret = sceNetAdhocctlGetState(&ctl_state);
  if (ret < 0)
  {
    adhoc_log_sce_error("sceNetAdhocctlGetState", st->is_host ? "HOST" : "SCAN", ret);
    return ret;
  }

  if (ctl_state == ADHOC_CTL_CONNECTED)
  {
    if (ensure_pdp_socket(st) < 0)
      return -1;
    if (st->has_peer)
      return 1;
    return find_first_peer(st);
  }

  if (!st->is_host && !st->join_issued)
  {
    SceNetAdhocctlScanInfo scans[8];
    int len = (int)sizeof(scans);
    SceNetAdhocctlScanInfo *s;

    /* Wait until adhocctl finishes scanning before calling Join */
    if (ctl_state == ADHOC_CTL_SCANNING)
      return 0;

    memset(scans, 0, sizeof(scans));
    ret = sceNetAdhocctlGetScanInfo(&len, scans);
    if (ret == 0 && len > 0)
    {
      for (s = scans; s != NULL; s = s->next)
      {
        if (strncmp(s->name, st->room_code, 8) == 0)
        {
          if ((++st->scan_poll_div % 30u) == 1u)
          {
            adhoc_log_write(ADHOC_SEV_INF, "PSP", "SCAN",
                            "found room=%.8s ch=%d ctl_state=%d", s->name, s->channel, ctl_state);
          }
          ret = sceNetAdhocctlJoin(s);
          if (ret == ADHOC_CTL_BUSY)
          {
            if ((st->scan_poll_div % 60u) == 1u)
              adhoc_log_write(ADHOC_SEV_WRN, "PSP", "SCAN",
                              "sceNetAdhocctlJoin 0x80410B10 ctl_state=%d", ctl_state);
            return 0;
          }
          if (ret < 0)
          {
            adhoc_log_sce_error("sceNetAdhocctlJoin", "SCAN", ret);
            return ret;
          }
          st->join_issued = 1;
          st->stage_group = 1;
          adhoc_log_write(ADHOC_SEV_INF, "PSP", "JOIN",
                          "joining room=%.8s ch=%d", s->name, s->channel);
          return 0;
        }
      }
    }
    /* Re-trigger scan only ~once per second instead of every frame */
    if ((++st->scan_poll_div % 60u) == 0u)
    {
      ret = sceNetAdhocctlScan();
      if (ret < 0 && ret != ADHOC_CTL_BUSY)
        adhoc_log_sce_error("sceNetAdhocctlScan", "SCAN", ret);
    }
  }

  return 0;
}

static int psp_send(void *ctx, const void *buf, uint32_t len)
{
  PspAdhocState *st = (PspAdhocState *)ctx;
  int ret;
  if (st->pdp_id < 0 || !st->has_peer)
    return 0;
  ret = sceNetAdhocPdpSend(st->pdp_id, st->peer_mac, ADHOC_PDP_PORT,
                           (void *)buf, (unsigned int)len, 0, 1);
  if (ret == ADHOC_WOULD_BLOCK_1 || ret == ADHOC_WOULD_BLOCK_2)
    return 0;
  return ret;
}

static int psp_recv(void *ctx, void *buf, uint32_t max_len)
{
  PspAdhocState *st = (PspAdhocState *)ctx;
  unsigned char src_mac[6];
  unsigned short src_port = 0;
  int data_len = (int)max_len;
  int ret;

  if (st->pdp_id < 0)
    return 0;

  ret = sceNetAdhocPdpRecv(st->pdp_id, src_mac, &src_port, buf, &data_len, 0, 1);
  if (ret == ADHOC_WOULD_BLOCK_1 || ret == ADHOC_WOULD_BLOCK_2)
    return 0;
  if (ret < 0)
    return ret;
  if (data_len <= 0)
    return 0;
  return data_len;
}

static void psp_get_mac_str(void *ctx, char *out, uint32_t max_len)
{
  PspAdhocState *st = (PspAdhocState *)ctx;
  format_mac(st->my_mac, out, max_len);
}

static void cb_multi_complete(void *ctx, uint16_t m0, uint16_t m1,
                              uint16_t m2, uint16_t m3,
                              uint16_t new_siocnt, int raise_irq)
{
  (void)ctx;
  adhoc_memory_on_multi_complete(m0, m1, m2, m3, new_siocnt, raise_irq);
}

static void cb_sio32_complete(void *ctx, uint32_t d, uint16_t new_siocnt, int raise_irq)
{
  (void)ctx;
  adhoc_memory_on_sio32_complete(d, new_siocnt, raise_irq);
}

void adhoc_psp_bootstrap(const char *base_path)
{
  AdhocTransport tr;
  AdhocSioCallbacks cb;

  adhoc_log_init(base_path, ADHOC_LOG_INFO);
  adhoc_log_write(ADHOC_SEV_INF, "SYS", "IDLE", "ShadowGBA adhoc initialized");

  tr.ctx = &g_psp;
  tr.init = psp_init;
  tr.poll_peer = psp_poll_peer;
  tr.send = psp_send;
  tr.recv = psp_recv;
  tr.get_mac_str = psp_get_mac_str;
  tr.shutdown = psp_shutdown;

  cb.ctx = &g_psp;
  cb.now_ms = psp_now_ms;
  cb.on_sio_multi_complete = cb_multi_complete;
  cb.on_sio32_complete = cb_sio32_complete;

  adhoc_link_init_global(&tr, &cb);
}

void adhoc_psp_shutdown(void)
{
  adhoc_link_disconnect("app_shutdown");
  adhoc_log_shutdown();
}
#else
void adhoc_psp_bootstrap(const char *base_path)
{
  adhoc_log_init(base_path, ADHOC_LOG_INFO);
}

void adhoc_psp_shutdown(void)
{
  adhoc_log_shutdown();
}
#endif
