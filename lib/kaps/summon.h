/* The rule behind Summon, and what goes over MQTT for it
 * (docs/architecture/summon.md). There is a summon while the last summon's id
 * differs from the last cleared id; the phone follows the same rule. */
#ifndef KAPS_SUMMON_H
#define KAPS_SUMMON_H

#include <stddef.h>

#include "buf.h"

#define KAPS_SUMMON_TOPIC "kaps/ipod/summon"
#define KAPS_CLEAR_TOPIC "kaps/ipod/clear"
#define KAPS_CONFIG_TOPIC "kaps/ipod/config"
#define KAPS_AVATAR_TOPIC "kaps/ipod/avatar"
#define KAPS_STATUS_TOPIC "kaps/ipod/status"

#define KAPS_SUMMON_ID_SIZE 33
#define KAPS_OWNER_MAX 24       /* characters */
#define KAPS_OWNER_SIZE 97      /* bytes: 4 for each, and the NUL */
#define KAPS_AVATAR_MAX 65536   /* bytes */
#define KAPS_SUMMON_WAIT_SECONDS 10
#define KAPS_SUMMON_HOLD_SECONDS 1.0

typedef enum { KAPS_SUMMON_IDLE, KAPS_SUMMON_SENDING, KAPS_SUMMON_ACTIVE, KAPS_SUMMON_FAILED } kaps_summon_state;

typedef struct {
  char id[KAPS_SUMMON_ID_SIZE];      /* the last summon the broker has; "" for none */
  char cleared[KAPS_SUMMON_ID_SIZE]; /* the last one the phone cleared */
  char sending[KAPS_SUMMON_ID_SIZE]; /* the one on its way; "" for none */
  int failed;
} kaps_summon;

void kaps_summon_init(kaps_summon *s);
kaps_summon_state kaps_summon_state_of(const kaps_summon *s);

/* Starts a summon. Returns 0 when one is active or on its way already. */
int kaps_summon_begin(kaps_summon *s, const char *id);
/* The broker has it. An attempt that was given up is ignored. */
void kaps_summon_confirmed(kaps_summon *s, const char *id);
/* It couldn't be sent, or took too long. */
void kaps_summon_give_up(kaps_summon *s);
/* The page was left: a failure isn't shown again. */
void kaps_summon_forget_failure(kaps_summon *s);
/* What the broker says, on connecting and whenever it changes. */
void kaps_summon_heard(kaps_summon *s, const char *id);
void kaps_summon_heard_clear(kaps_summon *s, const char *id);

/* Payloads. The readers return 1, or 0 for anything that isn't right. */
void kaps_summon_write(kaps_buf *out, const char *id, long at);
int kaps_summon_read_id(const char *json, size_t len, char id[KAPS_SUMMON_ID_SIZE]);
int kaps_summon_read_owner(const char *json, size_t len, char owner[KAPS_OWNER_SIZE]);
/* Whether bytes are a JPEG of an allowed size. */
int kaps_summon_is_picture(const void *data, size_t len);

/* The page's two lines and the banner. */
void kaps_summon_title(const kaps_summon *s, const char *owner, char *buf, size_t size);
void kaps_summon_detail(const kaps_summon *s, char *buf, size_t size);
/* The one line under the picture on the meeting screen. */
void kaps_summon_meeting_line(const kaps_summon *s, const char *owner, char *buf, size_t size);
/* The first character of the name, for the circle without a picture. */
void kaps_summon_initial(const char *owner, char buf[8]);

#endif
