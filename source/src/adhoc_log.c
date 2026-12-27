#include "adhoc_log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#ifdef __PSP__
#include <psprtc.h>
#endif

static char g_log_path[ADHOC_LOG_PATH_MAX];
static char g_old_path[ADHOC_LOG_PATH_MAX];
static FILE *g_log_fp = NULL;
static AdhocLogLevel g_log_level = ADHOC_LOG_INFO;
static AdhocLogClockFn g_clock_fn = NULL;
static int g_file_ok = 0;
static uint32_t g_file_bytes = 0;
static uint32_t g_rotations = 0;
static uint32_t g_err_count = 0;
static uint32_t g_wrn_count = 0;
static uint32_t g_err_seq = 0;
static int32_t g_last_sce_code = 0;
static char g_last_sce_api[48];
static AdhocErrorEntry g_err_ring[ADHOC_LOG_ERR_RING];
static uint32_t g_err_head = 0;
static AdhocTraceEntry g_trace_ring[ADHOC_LOG_TRACE_RING];
static uint32_t g_trace_head = 0;
static uint32_t g_trace_count = 0;

static void default_clock(AdhocLogTime *out)
{
#ifdef __PSP__
  ScePspDateTime dt;
  memset(&dt, 0, sizeof(dt));
  sceRtcGetCurrentClockLocalTime(&dt);
  out->year  = dt.year;
  out->month = (uint8_t)dt.month;
  out->day   = (uint8_t)dt.day;
  out->hour  = (uint8_t)dt.hour;
  out->min   = (uint8_t)dt.minute;
  out->sec   = (uint8_t)dt.second;
  out->msec  = (uint16_t)(dt.microsecond / 1000u);
#else
  out->year  = 2026;
  out->month = 1;
  out->day   = 1;
  out->hour  = 0;
  out->min   = 0;
  out->sec   = 0;
  out->msec  = 0;
#endif
}

static const char *sev_name(AdhocLogSeverity sev)
{
  switch (sev)
  {
    case ADHOC_SEV_ERR: return "ERR";
    case ADHOC_SEV_WRN: return "WRN";
    case ADHOC_SEV_INF: return "INF";
    case ADHOC_SEV_TRC: return "TRC";
    default:            return "LOG";
  }
}

static void build_paths(const char *base_path)
{
  size_t len;
  char sep = '/';
  if (!base_path || base_path[0] == '\0')
  {
    snprintf(g_log_path, sizeof(g_log_path), "adhoc_debug.log");
    snprintf(g_old_path, sizeof(g_old_path), "adhoc_debug.old");
    return;
  }

  len = strlen(base_path);
  if (base_path[len - 1] == '/' || base_path[len - 1] == '\\')
  {
    snprintf(g_log_path, sizeof(g_log_path), "%sadhoc_debug.log", base_path);
    snprintf(g_old_path, sizeof(g_old_path), "%sadhoc_debug.old", base_path);
  }
  else
  {
    snprintf(g_log_path, sizeof(g_log_path), "%s%cadhoc_debug.log", base_path, sep);
    snprintf(g_old_path, sizeof(g_old_path), "%s%cadhoc_debug.old", base_path, sep);
  }
}

static void open_log_file(const char *mode)
{
  long pos;
  if (g_log_fp != NULL)
  {
    fclose(g_log_fp);
    g_log_fp = NULL;
  }

  g_log_fp = fopen(g_log_path, mode);
  if (g_log_fp == NULL)
  {
    g_file_ok = 0;
    return;
  }

  g_file_ok = 1;
  if (fseek(g_log_fp, 0, SEEK_END) == 0)
  {
    pos = ftell(g_log_fp);
    g_file_bytes = (pos > 0) ? (uint32_t)pos : 0u;
  }
  else
  {
    g_file_bytes = 0u;
  }
}

static void rotate_if_needed(size_t pending_bytes)
{
  if (!g_file_ok || g_log_fp == NULL)
    return;
  if (g_file_bytes + (uint32_t)pending_bytes < ADHOC_LOG_MAX_BYTES)
    return;

  fclose(g_log_fp);
  g_log_fp = NULL;
  remove(g_old_path);
  rename(g_log_path, g_old_path);
  g_rotations++;
  g_file_bytes = 0u;
  open_log_file("wb");
}

void adhoc_log_set_clock(AdhocLogClockFn clock_fn)
{
  g_clock_fn = clock_fn;
}

void adhoc_log_init(const char *base_path, AdhocLogLevel level)
{
  memset(g_err_ring, 0, sizeof(g_err_ring));
  memset(g_trace_ring, 0, sizeof(g_trace_ring));
  g_last_sce_api[0] = '\0';
  g_last_sce_code = 0;
  g_err_count = 0;
  g_wrn_count = 0;
  g_err_seq = 0;
  g_err_head = 0;
  g_trace_head = 0;
  g_trace_count = 0;
  g_rotations = 0;
  g_file_bytes = 0;
  g_log_level = level;

  build_paths(base_path);
  if (level != ADHOC_LOG_OFF)
    open_log_file("ab");
  else
    g_file_ok = 0;
}

void adhoc_log_set_level(AdhocLogLevel level)
{
  g_log_level = level;
  if (level == ADHOC_LOG_OFF)
  {
    if (g_log_fp != NULL)
    {
      fclose(g_log_fp);
      g_log_fp = NULL;
    }
    return;
  }

  if (g_log_fp == NULL && g_log_path[0] != '\0')
    open_log_file("ab");
}

AdhocLogLevel adhoc_log_get_level(void)
{
  return g_log_level;
}

static int should_emit(AdhocLogSeverity sev)
{
  if (g_log_level == ADHOC_LOG_OFF)
    return 0;
  if (g_log_level == ADHOC_LOG_INFO && sev == ADHOC_SEV_TRC)
    return 0;
  return 1;
}

void adhoc_log_write(AdhocLogSeverity sev, const char *tag, const char *state,
                     const char *fmt, ...)
{
  AdhocLogTime t;
  char msg[160];
  char line[ADHOC_LOG_LINE_MAX];
  int line_len;
  va_list ap;

  if (sev == ADHOC_SEV_ERR)
    g_err_count++;
  else if (sev == ADHOC_SEV_WRN)
    g_wrn_count++;

  if (!should_emit(sev))
    return;

  if (g_clock_fn)
    g_clock_fn(&t);
  else
    default_clock(&t);

  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt ? fmt : "", ap);
  va_end(ap);

  line_len = snprintf(
      line, sizeof(line),
      "%04u-%02u-%02u %02u:%02u:%02u.%03u [%s] [%s] [%s] %s\n",
      (unsigned)t.year, (unsigned)t.month, (unsigned)t.day,
      (unsigned)t.hour, (unsigned)t.min, (unsigned)t.sec, (unsigned)t.msec,
      sev_name(sev), state ? state : "UNK", tag ? tag : "LINK", msg);

  if (line_len <= 0)
    return;
  if ((size_t)line_len >= sizeof(line))
    line_len = (int)(sizeof(line) - 1);

  if (g_log_fp == NULL && g_file_ok == 0)
    return;

  rotate_if_needed((size_t)line_len);
  if (g_log_fp != NULL)
  {
    size_t written = fwrite(line, 1, (size_t)line_len, g_log_fp);
    g_file_bytes += (uint32_t)written;
    if (sev != ADHOC_SEV_TRC)
      fflush(g_log_fp);
  }
}

void adhoc_log_sce_error(const char *api_name, const char *state, int32_t ret_code)
{
  AdhocErrorEntry *slot = &g_err_ring[g_err_head];
  g_err_head = (g_err_head + 1u) % ADHOC_LOG_ERR_RING;

  snprintf(slot->api, sizeof(slot->api), "%s", api_name ? api_name : "unknown");
  snprintf(slot->state, sizeof(slot->state), "%s", state ? state : "UNK");
  slot->code = ret_code;
  slot->seq_id = ++g_err_seq;

  g_last_sce_code = ret_code;
  snprintf(g_last_sce_api, sizeof(g_last_sce_api), "%s", slot->api);

  adhoc_log_write(ADHOC_SEV_ERR, "SCE", state, "%s failed ret=0x%08X",
                  slot->api, (unsigned int)ret_code);
}

void adhoc_log_record_packet(const char *dir, uint16_t seq, uint8_t type,
                             uint16_t siocnt, uint16_t payload0, uint16_t crc16)
{
  AdhocTraceEntry *slot = &g_trace_ring[g_trace_head];
  g_trace_head = (g_trace_head + 1u) % ADHOC_LOG_TRACE_RING;
  g_trace_count++;

  snprintf(slot->dir, sizeof(slot->dir), "%s", dir ? dir : "?");
  slot->seq = seq;
  slot->type = type;
  slot->siocnt = siocnt;
  slot->payload0 = payload0;
  slot->crc16 = crc16;

  if (g_log_level == ADHOC_LOG_VERBOSE)
  {
    adhoc_log_write(ADHOC_SEV_TRC, "PKT", "CONN",
                    "%s seq=%u type=%u siocnt=0x%04X p0=0x%04X crc=0x%04X",
                    slot->dir, (unsigned)seq, (unsigned)type,
                    (unsigned)siocnt, (unsigned)payload0, (unsigned)crc16);
  }
}

void adhoc_log_clear(void)
{
  if (g_log_fp != NULL)
  {
    fclose(g_log_fp);
    g_log_fp = NULL;
  }
  if (g_old_path[0] != '\0')
    remove(g_old_path);
  if (g_log_path[0] != '\0')
    remove(g_log_path);

  g_file_bytes = 0;
  g_rotations = 0;
  g_err_count = 0;
  g_wrn_count = 0;
  g_last_sce_code = 0;
  g_last_sce_api[0] = '\0';
  memset(g_err_ring, 0, sizeof(g_err_ring));
  memset(g_trace_ring, 0, sizeof(g_trace_ring));
  g_err_head = 0;
  g_trace_head = 0;
  g_trace_count = 0;

  if (g_log_level != ADHOC_LOG_OFF)
    open_log_file("wb");
}

void adhoc_log_shutdown(void)
{
  if (g_log_fp != NULL)
  {
    fflush(g_log_fp);
    fclose(g_log_fp);
    g_log_fp = NULL;
  }
}

void adhoc_log_get_snapshot(AdhocLogSnapshot *out)
{
  if (!out)
    return;
  out->level = g_log_level;
  out->file_ok = g_file_ok;
  out->file_bytes = g_file_bytes;
  out->rotations = g_rotations;
  out->err_count = g_err_count;
  out->wrn_count = g_wrn_count;
  out->last_sce_code = g_last_sce_code;
  snprintf(out->last_sce_api, sizeof(out->last_sce_api), "%s", g_last_sce_api);
  out->trace_count = g_trace_count;
  memcpy(out->last_errors, g_err_ring, sizeof(g_err_ring));
}
