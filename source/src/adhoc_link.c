#include "adhoc_link.h"
#include "adhoc_log.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static AdhocLinkContext g_link_ctx;
static int g_link_initialized = 0;
static char g_configured_room[ADHOC_ROOM_CODE_MAX + 1] = ADHOC_DEFAULT_ROOM;

const char *adhoc_link_state_name(AdhocLinkState state)
{
  switch (state)
  {
    case LINK_IDLE:          return "IDLE";
    case LINK_INIT:          return "INIT";
    case LINK_HOSTING:       return "HOST";
    case LINK_SCANNING:      return "SCAN";
    case LINK_JOINING:       return "JOIN";
    case LINK_CONNECTED:     return "CONN";
    case LINK_DISCONNECTING: return "DISC";
    case LINK_ERROR:         return "ERR";
    default:                 return "UNK";
  }
}

static uint32_t get_now_ms(const AdhocLinkContext *ctx)
{
  if (ctx && ctx->cb.now_ms)
    return ctx->cb.now_ms(ctx->cb.ctx);
  return 0u;
}

static void set_state(AdhocLinkContext *ctx, AdhocLinkState next, const char *reason)
{
  AdhocLinkState prev = ctx->state;
  if (prev == next)
    return;
  ctx->state = next;
  ctx->state_entered_ms = get_now_ms(ctx);
  adhoc_log_write(ADHOC_SEV_INF, "FSM", adhoc_link_state_name(next),
                  "%s -> %s (%s)",
                  adhoc_link_state_name(prev),
                  adhoc_link_state_name(next),
                  reason ? reason : "ok");
}

uint16_t adhoc_crc16_ccitt(const uint8_t *data, uint32_t len)
{
  uint16_t crc = 0xFFFFu;
  uint32_t i, b;
  for (i = 0; i < len; i++)
  {
    crc ^= (uint16_t)((uint16_t)data[i] << 8);
    for (b = 0; b < 8; b++)
    {
      if (crc & 0x8000u)
        crc = (uint16_t)((crc << 1) ^ 0x1021u);
      else
        crc = (uint16_t)(crc << 1);
    }
  }
  return crc;
}

void adhoc_sanitize_room_code(const char *in, char out[ADHOC_ROOM_CODE_MAX + 1])
{
  size_t w = 0;
  if (in != NULL)
  {
    while (*in != '\0' && w < ADHOC_ROOM_CODE_MAX)
    {
      unsigned char ch = (unsigned char)*in++;
      if (isalnum(ch))
        out[w++] = (char)toupper(ch);
    }
  }
  if (w == 0)
  {
    memcpy(out, ADHOC_DEFAULT_ROOM, ADHOC_ROOM_CODE_MAX + 1);
    return;
  }
  out[w] = '\0';
}

static void put_u16_le(uint8_t *dst, uint16_t v)
{
  dst[0] = (uint8_t)(v & 0xFFu);
  dst[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static uint16_t get_u16_le(const uint8_t *src)
{
  return (uint16_t)((uint16_t)src[0] | ((uint16_t)src[1] << 8));
}

void adhoc_packet_encode(const LinkPacket *pkt, uint8_t out[ADHOC_PACKET_SIZE])
{
  uint16_t crc;
  out[0] = 'S';
  out[1] = 'G';
  out[2] = 'B';
  out[3] = 'A';
  out[4] = pkt->version;
  out[5] = pkt->type;
  out[6] = pkt->player_id;
  out[7] = pkt->flags;
  put_u16_le(&out[8],  pkt->seq);
  put_u16_le(&out[10], pkt->siocnt);
  put_u16_le(&out[12], pkt->payload[0]);
  put_u16_le(&out[14], pkt->payload[1]);
  crc = adhoc_crc16_ccitt(out, 16u);
  put_u16_le(&out[16], crc);
}

int adhoc_packet_decode(const uint8_t in[ADHOC_PACKET_SIZE], uint32_t len, LinkPacket *out)
{
  uint16_t expected, got;
  if (!in || !out || len != ADHOC_PACKET_SIZE)
    return -1;
  if (in[0] != 'S' || in[1] != 'G' || in[2] != 'B' || in[3] != 'A')
    return -2;
  if (in[4] != ADHOC_PROTO_VERSION)
    return -3;
  if (in[6] > 1u)
    return -4;

  expected = adhoc_crc16_ccitt(in, 16u);
  got = get_u16_le(&in[16]);
  if (expected != got)
    return -5;

  out->magic[0]   = 'S';
  out->magic[1]   = 'G';
  out->magic[2]   = 'B';
  out->magic[3]   = 'A';
  out->version    = in[4];
  out->type       = in[5];
  out->player_id  = in[6];
  out->flags      = in[7];
  out->seq        = get_u16_le(&in[8]);
  out->siocnt     = get_u16_le(&in[10]);
  out->payload[0] = get_u16_le(&in[12]);
  out->payload[1] = get_u16_le(&in[14]);
  out->crc16      = got;
  return 0;
}

static int send_packet(AdhocLinkContext *ctx, uint8_t type, uint16_t siocnt,
                       uint16_t p0, uint16_t p1)
{
  LinkPacket pkt;
  uint8_t wire[ADHOC_PACKET_SIZE];
  int ret;

  if (!ctx->transport.send)
    return -1;

  memset(&pkt, 0, sizeof(pkt));
  pkt.version    = ADHOC_PROTO_VERSION;
  pkt.type       = type;
  pkt.player_id  = ctx->player_id;
  pkt.seq        = ++ctx->tx_seq;
  pkt.siocnt     = siocnt;
  pkt.payload[0] = p0;
  pkt.payload[1] = p1;

  adhoc_packet_encode(&pkt, wire);
  pkt.crc16 = get_u16_le(&wire[16]);

  ret = ctx->transport.send(ctx->transport.ctx, wire, sizeof(wire));
  if (ret < 0)
  {
    adhoc_log_sce_error("transport.send", adhoc_link_state_name(ctx->state), ret);
    return ret;
  }

  ctx->tx_packets++;
  ctx->last_tx_ms = get_now_ms(ctx);
  adhoc_log_record_packet("TX", pkt.seq, pkt.type, pkt.siocnt, pkt.payload[0], pkt.crc16);
  return 0;
}

static void finish_multi(AdhocLinkContext *ctx, uint16_t host_word, uint16_t client_word)
{
  uint16_t new_siocnt = ctx->last_siocnt;
  int raise_irq = ((new_siocnt & 0x4000u) != 0u) ? 1 : 0;

  /* Clear start bit (7), set ready bits (2,3), set ID bits (4,5) = player_id */
  new_siocnt &= (uint16_t)~0x00B0u;
  new_siocnt |= 0x000Cu;
  new_siocnt |= (uint16_t)((ctx->player_id & 0x03u) << 4);

  ctx->last_siocnt = new_siocnt;
  ctx->sio_pending = 0;

  if (ctx->cb.on_sio_multi_complete)
  {
    ctx->cb.on_sio_multi_complete(ctx->cb.ctx, host_word, client_word,
                                  0xFFFFu, 0xFFFFu, new_siocnt, raise_irq);
  }
}

static void finish_sio32(AdhocLinkContext *ctx, uint32_t peer_word)
{
  uint16_t new_siocnt = (uint16_t)(ctx->last_siocnt & (uint16_t)~0x0080u);
  int raise_irq = ((new_siocnt & 0x4000u) != 0u) ? 1 : 0;

  ctx->last_siocnt = new_siocnt;
  ctx->sio_pending = 0;

  if (ctx->cb.on_sio32_complete)
    ctx->cb.on_sio32_complete(ctx->cb.ctx, peer_word, new_siocnt, raise_irq);
}

void adhoc_link_ctx_init(AdhocLinkContext *ctx, const AdhocTransport *transport,
                         const AdhocSioCallbacks *cb)
{
  memset(ctx, 0, sizeof(*ctx));
  adhoc_sanitize_room_code(ADHOC_DEFAULT_ROOM, ctx->room_code);
  if (transport)
    ctx->transport = *transport;
  if (cb)
    ctx->cb = *cb;
  ctx->state = LINK_IDLE;
}

static int start_common(AdhocLinkContext *ctx, const char *room_code, int is_host)
{
  int ret;
  if (ctx->state != LINK_IDLE)
    adhoc_link_ctx_disconnect(ctx, "restart");

  ctx->is_host = is_host ? 1 : 0;
  ctx->player_id = is_host ? 0u : 1u;
  ctx->tx_seq = 0;
  ctx->last_rx_seq = 0;
  ctx->has_rx_seq = 0;
  ctx->rtt_ms = 0;
  ctx->tx_packets = 0;
  ctx->rx_packets = 0;
  ctx->rx_drop = 0;
  ctx->rx_crc_err = 0;
  ctx->sio_pending = 0;
  ctx->pending_is_32 = 0;
  adhoc_sanitize_room_code(room_code, ctx->room_code);

  set_state(ctx, LINK_INIT, is_host ? "start_host" : "start_join");
  if (!ctx->transport.init)
  {
    adhoc_log_write(ADHOC_SEV_ERR, "NET", "INIT", "missing transport backend");
    set_state(ctx, LINK_ERROR, "no_backend");
    set_state(ctx, LINK_IDLE, "cleanup");
    return -1;
  }

  ret = ctx->transport.init(ctx->transport.ctx, ctx->room_code, ctx->is_host);
  if (ret < 0)
  {
    adhoc_log_sce_error("transport.init", "INIT", ret);
    if (ctx->transport.shutdown)
      ctx->transport.shutdown(ctx->transport.ctx);
    set_state(ctx, LINK_ERROR, "init_failed");
    set_state(ctx, LINK_IDLE, "cleanup");
    return ret;
  }

  set_state(ctx, is_host ? LINK_HOSTING : LINK_SCANNING, ctx->room_code);
  return 0;
}

int adhoc_link_ctx_start_host(AdhocLinkContext *ctx, const char *room_code)
{
  return start_common(ctx, room_code, 1);
}

int adhoc_link_ctx_start_join(AdhocLinkContext *ctx, const char *room_code)
{
  return start_common(ctx, room_code, 0);
}

void adhoc_link_ctx_disconnect(AdhocLinkContext *ctx, const char *reason)
{
  if (ctx->state == LINK_IDLE)
    return;

  if (ctx->state == LINK_CONNECTED)
    (void)send_packet(ctx, PKT_DISCONNECT, ctx->last_siocnt, 0u, 0u);

  set_state(ctx, LINK_DISCONNECTING, reason ? reason : "disconnect");
  if (ctx->transport.shutdown)
    ctx->transport.shutdown(ctx->transport.ctx);

  ctx->sio_pending = 0;
  ctx->has_rx_seq = 0;
  set_state(ctx, LINK_IDLE, "closed");
}

static void handle_packet(AdhocLinkContext *ctx, const LinkPacket *pkt, uint32_t now)
{
  if (pkt->type == PKT_DISCONNECT)
  {
    adhoc_log_write(ADHOC_SEV_INF, "NET", adhoc_link_state_name(ctx->state),
                    "peer requested disconnect");
    if (ctx->transport.shutdown)
      ctx->transport.shutdown(ctx->transport.ctx);
    ctx->sio_pending = 0;
    set_state(ctx, LINK_IDLE, "peer_disconnect");
    return;
  }

  ctx->last_rx_ms = now;
  ctx->rx_packets++;
  adhoc_log_record_packet("RX", pkt->seq, pkt->type, pkt->siocnt, pkt->payload[0], pkt->crc16);

  if (ctx->is_host && ctx->state == LINK_HOSTING && pkt->type == PKT_HELLO)
  {
    set_state(ctx, LINK_CONNECTED, "peer_hello");
    ctx->last_ping_ms = now;
    (void)send_packet(ctx, PKT_HELLO_ACK, 0u, 0u, 0u);
    return;
  }

  if (!ctx->is_host && (ctx->state == LINK_JOINING || ctx->state == LINK_SCANNING) &&
      pkt->type == PKT_HELLO_ACK)
  {
    set_state(ctx, LINK_CONNECTED, "hello_ack");
    ctx->last_ping_ms = now;
    return;
  }

  if (ctx->state != LINK_CONNECTED)
    return;

  if (pkt->type == PKT_PING)
  {
    (void)send_packet(ctx, PKT_PONG, 0u, pkt->payload[0], pkt->payload[1]);
    return;
  }

  if (pkt->type == PKT_PONG)
  {
    uint32_t sent = (uint32_t)pkt->payload[0] | ((uint32_t)pkt->payload[1] << 16);
    if (now >= sent)
      ctx->rtt_ms = now - sent;
    return;
  }

  if (pkt->type == PKT_SIO_MULTI || pkt->type == PKT_SIO_32)
  {
    if (ctx->has_rx_seq && pkt->seq == ctx->last_rx_seq)
    {
      ctx->rx_drop++;
      adhoc_log_write(ADHOC_SEV_WRN, "PKT", "CONN", "duplicate seq=%u dropped",
                      (unsigned)pkt->seq);
      return;
    }
    ctx->has_rx_seq = 1;
    ctx->last_rx_seq = pkt->seq;
  }

  if (pkt->type == PKT_SIO_MULTI)
  {
    if (ctx->is_host)
    {
      finish_multi(ctx, ctx->local_send16, pkt->payload[0]);
    }
    else
    {
      (void)send_packet(ctx, PKT_SIO_MULTI, ctx->last_siocnt, ctx->local_send16, 0u);
      finish_multi(ctx, pkt->payload[0], ctx->local_send16);
    }
    return;
  }

  if (pkt->type == PKT_SIO_32)
  {
    uint32_t peer_word = (uint32_t)pkt->payload[0] | ((uint32_t)pkt->payload[1] << 16);
    if (!ctx->is_host && !ctx->sio_pending)
    {
      (void)send_packet(ctx, PKT_SIO_32, ctx->last_siocnt,
                        (uint16_t)(ctx->local_send32 & 0xFFFFu),
                        (uint16_t)(ctx->local_send32 >> 16));
    }
    finish_sio32(ctx, peer_word);
  }
}

void adhoc_link_ctx_poll(AdhocLinkContext *ctx)
{
  uint8_t wire[ADHOC_PACKET_SIZE];
  uint32_t now;
  int n, polls;

  if (ctx->state == LINK_IDLE || ctx->state == LINK_ERROR || ctx->state == LINK_DISCONNECTING)
    return;

  now = get_now_ms(ctx);

  if (ctx->state == LINK_HOSTING || ctx->state == LINK_SCANNING || ctx->state == LINK_JOINING)
  {
    if (now - ctx->state_entered_ms >= ADHOC_PAIR_TIMEOUT_MS)
    {
      ctx->timeout_count++;
      adhoc_log_write(ADHOC_SEV_ERR, "NET", adhoc_link_state_name(ctx->state),
                      "pairing timeout after %ums", (unsigned)ADHOC_PAIR_TIMEOUT_MS);
      adhoc_link_ctx_disconnect(ctx, "pair_timeout");
      return;
    }

    if (ctx->transport.poll_peer)
    {
      int pr = ctx->transport.poll_peer(ctx->transport.ctx);
      if (pr < 0)
      {
        adhoc_log_sce_error("transport.poll_peer", adhoc_link_state_name(ctx->state), pr);
        adhoc_link_ctx_disconnect(ctx, "poll_error");
        return;
      }
      if (pr > 0 && !ctx->is_host && ctx->state == LINK_SCANNING)
      {
        set_state(ctx, LINK_JOINING, "peer_found");
        ctx->last_tx_ms = now;
        (void)send_packet(ctx, PKT_HELLO, 0u, 0u, 0u);
      }
      else if (pr > 0 && !ctx->is_host && ctx->state == LINK_JOINING &&
               (now - ctx->last_tx_ms >= 300u))
      {
        ctx->last_tx_ms = now;
        (void)send_packet(ctx, PKT_HELLO, 0u, 0u, 0u);
      }
    }
  }

  for (polls = 0; polls < 4 && ctx->transport.recv; polls++)
  {
    LinkPacket pkt;
    int dec;
    n = ctx->transport.recv(ctx->transport.ctx, wire, sizeof(wire));
    if (n == 0)
      break;
    if (n < 0)
    {
      adhoc_log_sce_error("transport.recv", adhoc_link_state_name(ctx->state), n);
      break;
    }
    dec = adhoc_packet_decode(wire, (uint32_t)n, &pkt);
    if (dec != 0)
    {
      ctx->rx_drop++;
      if (dec == -5)
        ctx->rx_crc_err++;
      adhoc_log_write(ADHOC_SEV_WRN, "PKT", adhoc_link_state_name(ctx->state),
                      "dropped bad packet len=%d err=%d", n, dec);
      continue;
    }
    handle_packet(ctx, &pkt, now);
    if (ctx->state == LINK_IDLE)
      return;
  }

  if (ctx->state == LINK_CONNECTED)
  {
    if (now - ctx->last_rx_ms >= ADHOC_CONN_TIMEOUT_MS)
    {
      ctx->timeout_count++;
      adhoc_log_write(ADHOC_SEV_ERR, "NET", "CONN",
                      "peer timeout after %ums (tx=%u rx=%u drop=%u crc=%u)",
                      (unsigned)ADHOC_CONN_TIMEOUT_MS,
                      (unsigned)ctx->tx_packets, (unsigned)ctx->rx_packets,
                      (unsigned)ctx->rx_drop, (unsigned)ctx->rx_crc_err);
      adhoc_link_ctx_disconnect(ctx, "conn_timeout");
      return;
    }

    if (ctx->is_host && (now - ctx->last_ping_ms >= ADHOC_PING_INTERVAL_MS))
    {
      ctx->last_ping_ms = now;
      (void)send_packet(ctx, PKT_PING, 0u,
                        (uint16_t)(now & 0xFFFFu),
                        (uint16_t)(now >> 16));
    }
  }
}

int adhoc_link_ctx_on_sio_write(AdhocLinkContext *ctx, uint32_t addr_offset,
                                uint32_t value, int width_bits)
{
  (void)width_bits;
  if (ctx->state != LINK_CONNECTED)
    return 0;

  switch (addr_offset)
  {
    case 0x120u:
      ctx->local_send32 = value;
      return 1;

    case 0x12Au:
      ctx->local_send16 = (uint16_t)(value & 0xFFFFu);
      return 1;

    case 0x134u:
      ctx->last_rcnt = (uint16_t)(value & 0xFFFFu);
      return 1;

    case 0x128u:
    {
      uint16_t siocnt = (uint16_t)(value & 0xFFFFu);
      uint16_t mode_bits = (uint16_t)(siocnt & 0x3000u);
      ctx->last_siocnt = siocnt;

      if ((ctx->last_rcnt & 0x8000u) == 0u && (siocnt & 0x0080u) != 0u)
      {
        if (mode_bits == 0x2000u) /* MULTIPLAYER */
        {
          if (ctx->is_host)
          {
            ctx->sio_pending = 1;
            ctx->pending_is_32 = 0;
            (void)send_packet(ctx, PKT_SIO_MULTI, siocnt, ctx->local_send16, 0u);
          }
          return 1;
        }
        if (mode_bits == 0x1000u) /* NORMAL32 */
        {
          ctx->sio_pending = 1;
          ctx->pending_is_32 = 1;
          (void)send_packet(ctx, PKT_SIO_32, siocnt,
                            (uint16_t)(ctx->local_send32 & 0xFFFFu),
                            (uint16_t)(ctx->local_send32 >> 16));
          return 1;
        }
      }
      return 1;
    }

    default:
      return 0;
  }
}

void adhoc_link_ctx_get_status(const AdhocLinkContext *ctx, AdhocLinkStatus *out)
{
  if (!out)
    return;
  out->state = ctx->state;
  out->is_host = ctx->is_host;
  out->player_id = ctx->player_id;
  memcpy(out->room_code, ctx->room_code, sizeof(out->room_code));
  out->rtt_ms = ctx->rtt_ms;
  out->tx_packets = ctx->tx_packets;
  out->rx_packets = ctx->rx_packets;
  out->rx_drop = ctx->rx_drop;
  out->rx_crc_err = ctx->rx_crc_err;
  out->timeout_count = ctx->timeout_count;
}

/* --- Global singleton wrappers --- */

void adhoc_link_init_global(const AdhocTransport *transport, const AdhocSioCallbacks *cb)
{
  adhoc_link_ctx_init(&g_link_ctx, transport, cb);
  g_link_initialized = 1;
}

int adhoc_link_start_host(const char *room_code)
{
  if (!g_link_initialized) return -1;
  return adhoc_link_ctx_start_host(&g_link_ctx, room_code ? room_code : g_configured_room);
}

int adhoc_link_start_join(const char *room_code)
{
  if (!g_link_initialized) return -1;
  return adhoc_link_ctx_start_join(&g_link_ctx, room_code ? room_code : g_configured_room);
}

void adhoc_link_disconnect(const char *reason)
{
  if (!g_link_initialized) return;
  adhoc_link_ctx_disconnect(&g_link_ctx, reason);
}

void adhoc_link_poll(void)
{
  if (!g_link_initialized) return;
  adhoc_link_ctx_poll(&g_link_ctx);
}

int adhoc_link_is_connected(void)
{
  return (g_link_initialized && g_link_ctx.state == LINK_CONNECTED) ? 1 : 0;
}

int adhoc_link_on_sio_write(uint32_t addr_offset, uint32_t value, int width_bits)
{
  if (!g_link_initialized) return 0;
  return adhoc_link_ctx_on_sio_write(&g_link_ctx, addr_offset, value, width_bits);
}

void adhoc_link_get_status(AdhocLinkStatus *out)
{
  if (!g_link_initialized)
  {
    if (out)
    {
      memset(out, 0, sizeof(*out));
      out->state = LINK_IDLE;
      memcpy(out->room_code, g_configured_room, ADHOC_ROOM_CODE_MAX + 1);
    }
    return;
  }
  adhoc_link_ctx_get_status(&g_link_ctx, out);
}

void adhoc_link_set_room_code(const char *room_code)
{
  adhoc_sanitize_room_code(room_code, g_configured_room);
}

const char *adhoc_link_get_room_code(void)
{
  return g_configured_room;
}
