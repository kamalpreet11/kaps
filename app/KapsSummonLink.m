#import "KapsSummonLink.h"

#import "KapsHTTPS.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/select.h>
#include <unistd.h>

#include "meetings.h"
#include "https.h"
#include "mqtt_session.h"
#include "summon.h"

#define KEEP_ALIVE_SECONDS 30
#define CONNECT_TIMEOUT_MS 10000
#define RETRY_FIRST_SECONDS 2
#define RETRY_LONGEST_SECONDS 60
#define SUMMON_PACKET 2 /* packet ids; the subscription is 1 */
#define STATUS_PACKET 3

@interface KapsSummonLink ()
- (void)run;
- (void)stay:(kaps_mqtt_session *)session;
- (void)heard:(const kaps_mqtt_packet *)packet;
- (void)poke;
@end

static void on_heard(void *context, const kaps_mqtt_packet *packet) { [(KapsSummonLink *)context heard:packet]; }

@implementation KapsSummonLink

- (id)initWithBroker:(const kaps_broker *)settings owner:(id<KapsSummonLinkOwner>)anOwner {
  if ((self = [super init])) {
    owner = anOwner;
    broker = malloc(sizeof *broker);
    lock = [[NSLock alloc] init];
    wake[0] = wake[1] = -1;
    if (broker == NULL || pipe(wake) != 0) {
      [self release];
      return nil;
    }
    *broker = *settings;
    fcntl(wake[0], F_SETFL, O_NONBLOCK);
    fcntl(wake[1], F_SETFL, O_NONBLOCK);
    [NSThread detachNewThreadSelector:@selector(run) toTarget:self withObject:nil]; /* keeps self until it ends */
  }
  return self;
}

- (void)dealloc {
  if (wake[0] >= 0) close(wake[0]);
  if (wake[1] >= 0) close(wake[1]);
  free(broker);
  [lock release];
  [outgoing release];
  [sent release];
  [super dealloc];
}

#pragma mark From the main thread

- (void)poke {
  write(wake[1], "", 1); /* a full pipe is awake already */
}

- (void)setOutgoing:(NSString *)summonId {
  [lock lock];
  [outgoing release];
  outgoing = [summonId copy];
  [lock unlock];
}

- (void)send:(NSString *)summonId {
  [self setOutgoing:summonId];
  [self poke];
}

- (void)cancel {
  [self setOutgoing:nil];
}

- (void)end {
  owner = nil;
  [lock lock];
  ended = YES;
  [lock unlock];
  [self poke];
}

#pragma mark On the thread

- (BOOL)hasEnded {
  [lock lock];
  BOOL value = ended;
  [lock unlock];
  return value;
}

- (NSString *)takeOutgoing {
  [lock lock];
  NSString *value = [[outgoing retain] autorelease];
  [lock unlock];
  return value;
}

- (void)drainPipe {
  char bytes[64];
  while (read(wake[0], bytes, sizeof bytes) > 0) {}
}

/* Until the time is up, or something is asked of the link. */
- (void)waitSeconds:(int)seconds {
  fd_set set;
  FD_ZERO(&set);
  FD_SET(wake[0], &set);
  struct timeval tv = {seconds, 0};
  select(wake[0] + 1, &set, NULL, NULL, &tv);
  [self drainPipe];
}

- (void)run {
  NSAutoreleasePool *outer = [[NSAutoreleasePool alloc] init];
  /* Everything Kaps hears from the broker comes over this one connection, meetings included. */
  static const char *const topics[] = {KAPS_SUMMON_TOPIC, KAPS_CLEAR_TOPIC,  KAPS_CONFIG_TOPIC,
                                       KAPS_AVATAR_TOPIC, KAPS_STATUS_TOPIC, KAPS_MEETINGS_TOPIC};
  kaps_mqtt_options options;
  memset(&options, 0, sizeof options);
  options.url = broker->url;
  options.tls.ca_file = [[KapsHTTPS caBundlePath] fileSystemRepresentation];
  options.tls.cert_file = broker->cert;
  options.tls.key_file = broker->key;
  options.tls.timeout_ms = CONNECT_TIMEOUT_MS;
  options.login.client_id = broker->user;
  options.login.user = broker->user;
  options.login.password = broker->password;
  options.login.keep_alive = KEEP_ALIVE_SECONDS;
  options.login.will_topic = KAPS_STATUS_TOPIC;
  options.login.will_payload = "offline";
  options.topics = topics;
  options.topic_count = sizeof topics / sizeof topics[0];

  int retry = RETRY_FIRST_SECONDS;
  while (![self hasEnded]) {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    kaps_net_error error;
    int refused;
    sayOnline = YES;
    kaps_mqtt_session *session = kaps_mqtt_open(&options, on_heard, self, &error, &refused);
    if (session != NULL) {
      retry = RETRY_FIRST_SECONDS;
      NSLog(@"Kaps summon: connected");
      [self stay:session];
    } else {
      NSLog(@"Kaps summon: no connection: %s%s", kaps_net_error_code(error), refused ? ", login refused" : "");
    }
    if (![self hasEnded]) {
      [self waitSeconds:retry];
      retry = MIN(retry * 2, RETRY_LONGEST_SECONDS);
    }
    [pool release];
  }
  [outer release];
}

/* Until the connection drops or the link ends. */
- (void)stay:(kaps_mqtt_session *)session {
  kaps_net_error error = KAPS_NET_OK;
  [sent release];
  sent = nil;
  while (error == KAPS_NET_OK && ![self hasEnded]) {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    if (sayOnline) {
      sayOnline = NO;
      error = kaps_mqtt_send(session, STATUS_PACKET, KAPS_STATUS_TOPIC, "online", 6, 1);
    }
    NSString *summonId = [self takeOutgoing];
    if (error == KAPS_NET_OK && summonId != nil && ![summonId isEqualToString:sent]) {
      [sent release];
      sent = [summonId copy];
      kaps_buf payload;
      kaps_buf_init(&payload);
      kaps_summon_write(&payload, [summonId UTF8String], (long)time(NULL));
      error = kaps_mqtt_send(session, SUMMON_PACKET, KAPS_SUMMON_TOPIC, payload.data, payload.len, 1);
      kaps_buf_free(&payload);
    }
    if (error == KAPS_NET_OK) error = kaps_mqtt_poll(session, wake[0], KEEP_ALIVE_SECONDS * 1000);
    [self drainPipe];
    [pool release];
  }
  if (error == KAPS_NET_OK) kaps_mqtt_send(session, STATUS_PACKET, KAPS_STATUS_TOPIC, "offline", 7, 1);
  else NSLog(@"Kaps summon: connection lost: %s", kaps_net_error_code(error));
  kaps_mqtt_close(session, error == KAPS_NET_OK);
}

- (void)heard:(const kaps_mqtt_packet *)packet {
  if (packet->type == KAPS_MQTT_PUBACK) {
    if (packet->id != SUMMON_PACKET || sent == nil) return;
    NSString *summonId = [[sent copy] autorelease];
    dispatch_async(dispatch_get_main_queue(), ^{ [owner linkConfirmed:summonId]; });
    return;
  }
  if (strcmp(packet->topic, KAPS_STATUS_TOPIC) == 0) {
    /* An older connection's goodbye can land after this one's hello. */
    if (packet->payload_len != 6 || memcmp(packet->payload, "online", 6) != 0) sayOnline = YES;
    return;
  }
  NSString *topic = [NSString stringWithUTF8String:packet->topic];
  NSData *payload = [NSData dataWithBytes:packet->payload length:packet->payload_len];
  dispatch_async(dispatch_get_main_queue(), ^{ [owner linkHeard:payload on:topic]; });
}

@end
