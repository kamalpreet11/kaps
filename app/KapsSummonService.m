#import "KapsSummonService.h"

#import "KapsSummonLink.h"

#include <stdlib.h>

#include "config.h"

#define UNNAMED @"Kaps's owner" /* until the phone sends a name */

NSString *const KapsBrokerMessageNotification = @"KapsBrokerMessage";
NSString *const KapsBrokerMessageTopic = @"topic";
NSString *const KapsBrokerMessagePayload = @"payload";

/* Read each time, so a change to kaps.conf counts from the next unlock. */
static BOOL read_broker(kaps_broker *broker) {
  NSData *text = [NSData dataWithContentsOfFile:@KAPS_CONFIG_DIR "/" KAPS_CONFIG_FILE];
  kaps_config *config = calloc(1, sizeof *config);
  if (config == NULL) return NO;
  kaps_config_parse([text bytes], [text length], config);
  BOOL found = kaps_config_broker(config, KAPS_CONFIG_DIR, broker) ? YES : NO;
  free(config);
  return found;
}

static NSString *new_id(void) {
  return [NSString stringWithFormat:@"%08x%08x%08x%08x", arc4random(), arc4random(), arc4random(), arc4random()];
}

@interface KapsSummonService () <KapsSummonLinkOwner>
- (void)save;
- (void)changed;
- (void)settle;
@end

@implementation KapsSummonService

@synthesize picture, owner;

- (id)initWithServices:(KapsCoreServices *)services stateDirectory:(NSString *)directory {
  if ((self = [super init])) {
    stateFile = [[directory stringByAppendingPathComponent:@"state.plist"] retain];
    pictureFile = [[directory stringByAppendingPathComponent:@"picture.jpg"] retain];
    kaps_summon_init(&summon);
    NSDictionary *saved = [NSDictionary dictionaryWithContentsOfFile:stateFile];
    NSString *last = [saved objectForKey:@"summon"], *cleared = [saved objectForKey:@"cleared"];
    if ([last isKindOfClass:[NSString class]]) kaps_summon_heard(&summon, [last UTF8String]);
    if ([cleared isKindOfClass:[NSString class]]) kaps_summon_heard_clear(&summon, [cleared UTF8String]);
    NSString *name = [saved objectForKey:@"owner"];
    owner = [([name isKindOfClass:[NSString class]] ? name : UNNAMED) copy];
    picture = [[UIImage alloc] initWithData:[NSData dataWithContentsOfFile:pictureFile]];
  }
  return self;
}

- (void)dealloc {
  [waitTimer invalidate];
  [link end];
  [link release];
  [stateFile release];
  [pictureFile release];
  [owner release];
  [picture release];
  [super dealloc];
}

- (void)start {
  kaps_broker *broker = malloc(sizeof *broker);
  if (link == nil && broker != NULL && read_broker(broker)) link = [[KapsSummonLink alloc] initWithBroker:broker owner:self];
  free(broker);
  [self changed];
}

/* A summon still on its way is given up. If the broker has it after all, it
 * says so on the next unlock. */
- (void)stop {
  [link end];
  [link release];
  link = nil;
  kaps_summon_give_up(&summon);
  [self settle];
}

#pragma mark For the views

- (BOOL)configured {
  return link != nil;
}

- (kaps_summon_state)state {
  return kaps_summon_state_of(&summon);
}

- (NSString *)title {
  char text[256];
  kaps_summon_title(&summon, [owner UTF8String], text, sizeof text);
  return [NSString stringWithUTF8String:text];
}

- (NSString *)detail {
  char text[64];
  kaps_summon_detail(&summon, text, sizeof text);
  return [NSString stringWithUTF8String:text];
}

- (NSString *)meetingLine {
  char text[256];
  kaps_summon_meeting_line(&summon, [owner UTF8String], text, sizeof text);
  return [NSString stringWithUTF8String:text];
}

- (NSString *)initial {
  char text[8];
  kaps_summon_initial([owner UTF8String], text);
  return [[NSString stringWithUTF8String:text] uppercaseString];
}

- (void)summonOwner {
  NSString *summonId = new_id();
  if (link == nil || !kaps_summon_begin(&summon, [summonId UTF8String])) return;
  [link send:summonId];
  [waitTimer invalidate];
  waitTimer = [NSTimer scheduledTimerWithTimeInterval:KAPS_SUMMON_WAIT_SECONDS target:self selector:@selector(waitedLongEnough) userInfo:nil repeats:NO];
  [self changed];
}

- (void)waitedLongEnough {
  waitTimer = nil;
  [link cancel];
  kaps_summon_give_up(&summon);
  NSLog(@"Kaps summon: no confirmation in %d seconds", KAPS_SUMMON_WAIT_SECONDS);
  [self changed];
}

- (void)forgetFailure {
  if ([self state] != KAPS_SUMMON_FAILED) return;
  kaps_summon_forget_failure(&summon);
  [self changed];
}

#pragma mark From the broker

/* After anything that may have settled the summon on its way. */
- (void)settle {
  if ([self state] != KAPS_SUMMON_SENDING) {
    [waitTimer invalidate];
    waitTimer = nil;
    [link cancel];
  }
  [self save];
  [self changed];
}

- (void)linkConfirmed:(NSString *)summonId {
  kaps_summon_confirmed(&summon, [summonId UTF8String]);
  [self settle];
}

- (void)linkHeard:(NSData *)payload on:(NSString *)topic {
  const char *bytes = [payload bytes];
  size_t len = [payload length];
  char summonId[KAPS_SUMMON_ID_SIZE], name[KAPS_OWNER_SIZE];
  if ([topic isEqualToString:@KAPS_SUMMON_TOPIC]) {
    if (kaps_summon_read_id(bytes, len, summonId)) kaps_summon_heard(&summon, summonId);
  } else if ([topic isEqualToString:@KAPS_CLEAR_TOPIC]) {
    if (kaps_summon_read_id(bytes, len, summonId)) kaps_summon_heard_clear(&summon, summonId);
  } else if ([topic isEqualToString:@KAPS_CONFIG_TOPIC]) {
    if (kaps_summon_read_owner(bytes, len, name)) {
      [owner release];
      owner = [[NSString alloc] initWithUTF8String:name];
    }
  } else if ([topic isEqualToString:@KAPS_AVATAR_TOPIC]) {
    UIImage *next = kaps_summon_is_picture(bytes, len) ? [UIImage imageWithData:payload] : nil;
    if (len > 0 && next == nil) {
      NSLog(@"Kaps summon: the picture couldn't be read");
      return;
    }
    if (next) [payload writeToFile:pictureFile atomically:YES];
    else [[NSFileManager defaultManager] removeItemAtPath:pictureFile error:NULL];
    [picture release];
    picture = [next retain];
  } else {
    /* Not Summon's: the connection is shared, so hand it on. */
    NSDictionary *message = [NSDictionary dictionaryWithObjectsAndKeys:topic, KapsBrokerMessageTopic, payload, KapsBrokerMessagePayload, nil];
    [[NSNotificationCenter defaultCenter] postNotificationName:KapsBrokerMessageNotification object:self userInfo:message];
    return;
  }
  [self settle];
}

- (void)save {
  NSDictionary *state = [NSDictionary dictionaryWithObjectsAndKeys:[NSString stringWithUTF8String:summon.id], @"summon",
                                                                   [NSString stringWithUTF8String:summon.cleared], @"cleared",
                                                                   owner, @"owner", nil];
  [state writeToFile:stateFile atomically:YES];
}

- (void)changed {
  [[NSNotificationCenter defaultCenter] postNotificationName:KapsServiceDidChangeNotification object:self];
}

@end
