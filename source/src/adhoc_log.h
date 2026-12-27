#ifndef ADHOC_LOG_H
#define ADHOC_LOG_H

#include <stddef.h>
#include <stdint.h>

#define ADHOC_LOG_MAX_BYTES   (262144u) /* 256 KB per file (512 KB incl. .old) */
#define ADHOC_LOG_ERR_RING    (8)
#define ADHOC_LOG_TRACE_RING  (32)
#define ADHOC_LOG_LINE_MAX    (256)
#define ADHOC_LOG_PATH_MAX    (512)

typedef enum
{
  ADHOC_LOG_OFF     = 0,
  ADHOC_LOG_INFO    = 1,
  ADHOC_LOG_VERBOSE = 2
} AdhocLogLevel;

typedef enum
{
  ADHOC_SEV_ERR = 0,
  ADHOC_SEV_WRN = 1,
  ADHOC_SEV_INF = 2,
  ADHOC_SEV_TRC = 3
} AdhocLogSeverity;

typedef struct
{
  uint16_t year;
  uint8_t  month;
  uint8_t  day;
  uint8_t  hour;
  uint8_t  min;
  uint8_t  sec;
  uint16_t msec;
} AdhocLogTime;

typedef void (*AdhocLogClockFn)(AdhocLogTime *out);

typedef struct
{
  char     api[48];
  char     state[24];
  int32_t  code;
  uint32_t seq_id;
} AdhocErrorEntry;

typedef struct
{
  char     dir[4];
  uint16_t seq;
  uint8_t  type;
  uint16_t siocnt;
  uint16_t payload0;
  uint16_t crc16;
} AdhocTraceEntry;

typedef struct
{
  AdhocLogLevel   level;
  int             file_ok;
  uint32_t        file_bytes;
  uint32_t        rotations;
  uint32_t        err_count;
  uint32_t        wrn_count;
  int32_t         last_sce_code;
  char            last_sce_api[48];
  uint32_t        trace_count;
  AdhocErrorEntry last_errors[ADHOC_LOG_ERR_RING];
} AdhocLogSnapshot;

void adhoc_log_set_clock(AdhocLogClockFn clock_fn);
void adhoc_log_init(const char *base_path, AdhocLogLevel level);
void adhoc_log_set_level(AdhocLogLevel level);
AdhocLogLevel adhoc_log_get_level(void);
void adhoc_log_write(AdhocLogSeverity sev, const char *tag, const char *state,
                     const char *fmt, ...);
void adhoc_log_sce_error(const char *api_name, const char *state, int32_t ret_code);
void adhoc_log_record_packet(const char *dir, uint16_t seq, uint8_t type,
                             uint16_t siocnt, uint16_t payload0, uint16_t crc16);
void adhoc_log_clear(void);
void adhoc_log_shutdown(void);
void adhoc_log_get_snapshot(AdhocLogSnapshot *out);

#endif /* ADHOC_LOG_H */
