#import "KapsChatService.h"

#import "KapsHTTPS.h"

#include <stdlib.h>

#include "chat_protocol.h"
#include "chat_store.h"
#include "config.h"

/* The agent may take a while; its own limit is a little shorter. */
#define REPLY_TIMEOUT_MS 120000
#define WORKING_SECONDS 3

static void new_id(char id[33]) {
  unsigned char raw[16];
  for (int i = 0; i < 16; i += 4) {
    u_int32_t r = arc4random();
    memcpy(raw + i, &r, 4);
  }
  kaps_chat_make_id(raw, id);
}

static NSString *path_string(const char *path) {
  return [[NSFileManager defaultManager] stringWithFileSystemRepresentation:path length:strlen(path)];
}

/* Read each time, so a change to kaps.conf needs no restart. */
static BOOL read_agent(kaps_agent *agent) {
  NSData *text = [NSData dataWithContentsOfFile:@KAPS_CONFIG_DIR "/" KAPS_CONFIG_FILE];
  kaps_config *config = calloc(1, sizeof *config);
  if (config == NULL) return NO;
  kaps_config_parse([text bytes], [text length], config);
  BOOL found = kaps_config_agent(config, KAPS_CONFIG_DIR, agent) ? YES : NO;
  free(config);
  return found;
}

@interface KapsChatService ()
- (void)save;
- (void)changed;
- (void)pump;
- (void)request;
- (void)answered:(KapsHTTPSResult *)result;
- (void)waitSeconds:(NSTimeInterval)seconds;
- (void)setProblem:(NSString *)text;
@end

@implementation KapsChatService

@synthesize chat, problem;

- (id)initWithServices:(KapsCoreServices *)services stateDirectory:(NSString *)directory {
  if ((self = [super init])) {
    stateFile = [[directory stringByAppendingPathComponent:@"chat.json"] retain];
    chat = calloc(1, sizeof *chat);
    NSData *saved = [NSData dataWithContentsOfFile:stateFile];
    if (kaps_chat_load(chat, [saved bytes], [saved length]) != 0) {
      if (saved != nil) NSLog(@"Kaps chat: the saved chat couldn't be read; starting a new one");
      char id[33];
      new_id(id);
      kaps_chat_init(chat, id);
    }
  }
  return self;
}

- (void)dealloc {
  [timer invalidate];
  kaps_chat_free(chat);
  free(chat);
  [stateFile release];
  [problem release];
  [super dealloc];
}

- (BOOL)configured {
  kaps_agent agent;
  return read_agent(&agent);
}

- (BOOL)thinking {
  return kaps_chat_in_flight(chat) ? YES : NO;
}

/* A request that was out when the iPod locked may be waiting on a dead
 * connection, so the turn is sent again. The agent runs each turn once. */
- (void)start {
  running = YES;
  generation++;
  requesting = NO;
  [self pump];
}

- (void)stop {
  running = NO;
  [timer invalidate];
  timer = nil;
}

- (BOOL)send:(NSString *)text {
  if (kaps_chat_send(chat, [text UTF8String]) != 0) return NO;
  kaps_chat_set_draft(chat, NULL);
  kaps_chat_retry(chat); /* a failed turn goes first, so everything stays in order */
  [self setProblem:nil];
  [self save];
  [self changed];
  [self pump];
  return YES;
}

- (void)retry {
  if (!kaps_chat_retry(chat)) return;
  [self setProblem:nil];
  [self save];
  [self changed];
  [self pump];
}

- (void)newChat {
  char id[33];
  new_id(id);
  generation++;
  requesting = NO;
  [timer invalidate];
  timer = nil;
  kaps_chat_free(chat);
  kaps_chat_init(chat, id);
  [self setProblem:nil];
  [self save];
  [self changed];
}

- (void)saveDraft:(NSString *)draft {
  kaps_chat_set_draft(chat, [draft UTF8String]);
  [self save];
}

/* Sends whatever is due: the turn that is out, or the waiting messages as a new one. */
- (void)pump {
  timer = nil;
  if (!running || requesting) return;
  if (!kaps_chat_in_flight(chat)) {
    char id[33];
    new_id(id);
    if (!kaps_chat_begin_turn(chat, id)) return;
    [self save];
    [self changed];
  }
  [self request];
}

- (void)waitSeconds:(NSTimeInterval)seconds {
  [timer invalidate];
  timer = running ? [NSTimer scheduledTimerWithTimeInterval:seconds target:self selector:@selector(pump) userInfo:nil repeats:NO] : nil;
}

- (void)request {
  kaps_agent agent;
  if (!read_agent(&agent)) {
    kaps_chat_give_up(chat);
    [self setProblem:@"The agent isn't set up. Add the agent lines to kaps.conf."];
    [self save];
    [self changed];
    return;
  }
  kaps_buf json;
  kaps_buf_init(&json);
  kaps_chat_request(chat, &json);
  NSData *body = [NSData dataWithBytes:json.data length:json.len];
  kaps_buf_free(&json);
  NSDictionary *headers = [NSDictionary dictionaryWithObjectsAndKeys:@"application/json", @"Content-Type",
                                                                     [NSString stringWithUTF8String:agent.secret], @"X-Kaps-Secret", nil];
  requesting = YES;
  NSUInteger asked = generation;
  [KapsHTTPS fetchAlongside:[NSString stringWithUTF8String:agent.url]
                     method:@"POST"
                    headers:headers
                       body:body
                 clientCert:path_string(agent.cert)
                        key:path_string(agent.key)
                    timeout:REPLY_TIMEOUT_MS
                 completion:^(KapsHTTPSResult *result) {
                   if (asked != generation) return; /* a new chat, or sent again after a lock */
                   requesting = NO;
                   [self answered:result];
                 }];
}

- (void)answered:(KapsHTTPSResult *)result {
  kaps_reply reply;
  kaps_chat_read_reply(result.ok, (int)result.status, [result.body bytes], [result.body length], chat->turn, &reply);
  /* Never the text: the log is readable by other apps. */
  NSLog(@"Kaps chat: %@, HTTP %ld in %ld ms", result.errorCode, (long)result.status, result.elapsedMs);
  int wait = -1;
  switch (reply.kind) {
    case KAPS_REPLY_DONE:
      kaps_chat_finish(chat, reply.text, (const char *const *)reply.remembered, reply.remembered_count);
      [self setProblem:nil];
      wait = 0;
      break;
    case KAPS_REPLY_WORKING: wait = WORKING_SECONDS; break;
    case KAPS_REPLY_UNREACHABLE:
      if (!running) break; /* locked: it goes again on unlock */
      wait = kaps_chat_connection_failed(chat);
      if (wait < 0) {
        /* The clock, a missing certificate and the like have better words of their own. */
        BOOL plain = result.ok || [result.errorCode isEqualToString:@"dns"] || [result.errorCode isEqualToString:@"connect"] ||
                     [result.errorCode isEqualToString:@"timeout"];
        [self setProblem:plain ? [NSString stringWithUTF8String:kaps_reply_problem(reply.kind)] : result.message];
      }
      break;
    default:
      kaps_chat_give_up(chat);
      [self setProblem:[NSString stringWithUTF8String:kaps_reply_problem(reply.kind)]];
      break;
  }
  kaps_reply_free(&reply);
  [self save];
  [self changed];
  if (wait == 0) [self pump];
  else if (wait > 0) [self waitSeconds:wait];
}

- (void)setProblem:(NSString *)text {
  if (text == problem) return;
  [problem release];
  problem = [text copy];
}

- (void)save {
  kaps_buf json;
  kaps_buf_init(&json);
  kaps_chat_save(chat, &json);
  if (!json.failed) {
    [[NSData dataWithBytes:json.data length:json.len] writeToFile:stateFile atomically:YES];
    NSDictionary *mine = [NSDictionary dictionaryWithObject:[NSNumber numberWithInt:0600] forKey:NSFilePosixPermissions];
    [[NSFileManager defaultManager] setAttributes:mine ofItemAtPath:stateFile error:NULL];
  }
  kaps_buf_free(&json);
}

- (void)changed {
  [[NSNotificationCenter defaultCenter] postNotificationName:KapsServiceDidChangeNotification object:self];
}

@end
