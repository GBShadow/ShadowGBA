#ifndef ADHOC_LINK_H
#define ADHOC_LINK_H

#include <stdint.h>

#define ADHOC_PACKET_SIZE       (18u)
#define ADHOC_PROTO_VERSION     (1u)
#define ADHOC_ROOM_CODE_MAX     (8)
#define ADHOC_DEFAULT_ROOM      "SHADOW01"
#define ADHOC_PAIR_TIMEOUT_MS   (15000u)
#define ADHOC_CONN_TIMEOUT_MS   (3000u)
#define ADHOC_PING_INTERVAL_MS  (500u)

typedef enum
{
  LINK_IDLE          = 0,
  LINK_INIT          = 1,
  LINK_HOSTING       = 2,
  LINK_SCANNING      = 3,
  LINK_JOINING       = 4,
  LINK_CONNECTED     = 5,
  LINK_DISCONNECTING = 6,
  LINK_ERROR         = 7
} AdhocLinkState;

typedef enum
{
  PKT_HELLO      = 1,
  PKT_HELLO_ACK  = 2,
  PKT_SIO_MULTI  = 3,
  PKT_SIO_32     = 4,
  PKT_PING       = 5,
  PKT_PONG       = 6,
  PKT_DISCONNECT = 7
} AdhocPacketType;

typedef struct
{
  char     magic[4];
  uint8_t  version;
  uint8_t  type;
  uint8_t  player_id;
  uint8_t  flags;
  uint16_t seq;
  uint16_t siocnt;
  uint16_t payload[2];
  uint16_t crc16;
} LinkPacket;

typedef struct
{
  void *ctx;
  int (*init)(void *ctx, const char *room_code, int is_host);
  int (*poll_peer)(void *ctx); /* 1 = peer ready, 0 = waiting, <0 = error */
  int (*send)(void *ctx, const void *buf, uint32_t len);
  int (*recv)(void *ctx, void *buf, uint32_t max_len); /* >0 bytes, 0 empty, <0 error */
  void (*get_mac_str)(void *ctx, char *out, uint32_t max_len);
  void (*shutdown)(void *ctx);
} AdhocTransport;

typedef struct
{
  void *ctx;
  uint32_t (*now_ms)(void *ctx);
  void (*on_sio_multi_complete)(void *ctx, uint16_t multi0, uint16_t multi1,
                                uint16_t multi2, uint16_t multi3,
                                uint16_t new_siocnt, int raise_irq);
  void (*on_sio32_complete)(void *ctx, uint32_t data32,
                            uint16_t new_siocnt, int raise_irq);
} AdhocSioCallbacks;

typedef struct
{
  AdhocLinkState state;
  int            is_host;
  uint8_t        player_id;
  char           room_code[ADHOC_ROOM_CODE_MAX + 1];
  uint16_t       tx_seq;
  uint16_t       last_rx_seq;
  int            has_rx_seq;
  uint32_t       state_entered_ms;
  uint32_t       last_rx_ms;
  uint32_t       last_tx_ms;
  uint32_t       last_ping_ms;
  uint32_t       rtt_ms;
  uint32_t       tx_packets;
  uint32_t       rx_packets;
  uint32_t       rx_drop;
  uint32_t       rx_crc_err;
  uint32_t       timeout_count;
  uint16_t       local_send16;
  uint32_t       local_send32;
  uint16_t       last_siocnt;
  uint16_t       last_rcnt;
  int            sio_pending;
  int            pending_is_32;
  AdhocTransport transport;
  AdhocSioCallbacks cb;
} AdhocLinkContext;

typedef struct
{
  AdhocLinkState state;
  int            is_host;
  uint8_t        player_id;
  char           room_code[ADHOC_ROOM_CODE_MAX + 1];
  uint32_t       rtt_ms;
  uint32_t       tx_packets;
  uint32_t       rx_packets;
  uint32_t       rx_drop;
  uint32_t       rx_crc_err;
  uint32_t       timeout_count;
} AdhocLinkStatus;

const char *adhoc_link_state_name(AdhocLinkState state);
uint16_t adhoc_crc16_ccitt(const uint8_t *data, uint32_t len);
void adhoc_sanitize_room_code(const char *in, char out[ADHOC_ROOM_CODE_MAX + 1]);
void adhoc_packet_encode(const LinkPacket *pkt, uint8_t out[ADHOC_PACKET_SIZE]);
int  adhoc_packet_decode(const uint8_t in[ADHOC_PACKET_SIZE], uint32_t len, LinkPacket *out);

void adhoc_link_ctx_init(AdhocLinkContext *ctx, const AdhocTransport *transport,
                         const AdhocSioCallbacks *cb);
int  adhoc_link_ctx_start_host(AdhocLinkContext *ctx, const char *room_code);
int  adhoc_link_ctx_start_join(AdhocLinkContext *ctx, const char *room_code);
void adhoc_link_ctx_disconnect(AdhocLinkContext *ctx, const char *reason);
void adhoc_link_ctx_poll(AdhocLinkContext *ctx);
int  adhoc_link_ctx_on_sio_write(AdhocLinkContext *ctx, uint32_t addr_offset,
                                 uint32_t value, int width_bits);
void adhoc_link_ctx_get_status(const AdhocLinkContext *ctx, AdhocLinkStatus *out);

/* Global singleton wrappers used by ShadowGBA memory.c / main.c / gui.c */
void adhoc_link_init_global(const AdhocTransport *transport, const AdhocSioCallbacks *cb);
int  adhoc_link_start_host(const char *room_code);
int  adhoc_link_start_join(const char *room_code);
void adhoc_link_disconnect(const char *reason);
void adhoc_link_poll(void);
int  adhoc_link_is_connected(void);
int  adhoc_link_on_sio_write(uint32_t addr_offset, uint32_t value, int width_bits);
void adhoc_link_get_status(AdhocLinkStatus *out);
void adhoc_link_set_room_code(const char *room_code);
const char *adhoc_link_get_room_code(void);

#endif /* ADHOC_LINK_H */
