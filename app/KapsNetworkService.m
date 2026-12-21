#import "KapsNetworkService.h"

#import "KapsHTTPS.h"

#include "config.h"

#define CHECK_TIMEOUT_MS 20000

@interface KapsNetworkCheck ()
- (id)initWithCheck:(const kaps_check *)check;
- (void)setChecking;
- (void)setResult:(KapsHTTPSResult *)result;
- (NSDictionary *)savedState;
- (void)restoreState:(NSDictionary *)state;
- (void)runWithCompletion:(void (^)(void))done;
@end

@implementation KapsNetworkCheck

@synthesize name, url, checking, errorCode, message, tlsVersion, status, elapsedMs;

static NSString *path_or_nil(const char *path) {
  return path[0] ? [[NSFileManager defaultManager] stringWithFileSystemRepresentation:path length:strlen(path)] : nil;
}

- (id)initWithCheck:(const kaps_check *)check {
  if ((self = [super init])) {
    name = [[NSString alloc] initWithUTF8String:check->name];
    url = [[NSString alloc] initWithUTF8String:check->url];
    certPath = [path_or_nil(check->cert) copy];
    keyPath = [path_or_nil(check->key) copy];
  }
  return self;
}

- (void)dealloc {
  [name release];
  [url release];
  [certPath release];
  [keyPath release];
  [errorCode release];
  [message release];
  [tlsVersion release];
  [super dealloc];
}

- (BOOL)usesClientCert {
  return certPath != nil;
}

- (void)setChecking {
  checking = YES;
}

- (void)setResult:(KapsHTTPSResult *)result {
  checking = NO;
  [errorCode release];
  [message release];
  [tlsVersion release];
  errorCode = [result.errorCode copy];
  message = [result.message copy];
  tlsVersion = [result.tlsVersion copy];
  status = result.status;
  elapsedMs = result.elapsedMs;
}

/* Only the outcome is saved: never a path, a secret or a reply body. */
- (NSDictionary *)savedState {
  if (errorCode == nil) return nil;
  return [NSDictionary dictionaryWithObjectsAndKeys:errorCode, @"error", message, @"message", tlsVersion, @"tls",
                                                    [NSNumber numberWithInteger:status], @"status",
                                                    [NSNumber numberWithLong:elapsedMs], @"ms", nil];
}

- (void)restoreState:(NSDictionary *)state {
  if (![[state objectForKey:@"error"] isKindOfClass:[NSString class]]) return;
  errorCode = [[state objectForKey:@"error"] copy];
  message = [[state objectForKey:@"message"] copy];
  tlsVersion = [[state objectForKey:@"tls"] copy];
  status = [[state objectForKey:@"status"] integerValue];
  elapsedMs = [[state objectForKey:@"ms"] longValue];
}

- (void)runWithCompletion:(void (^)(void))done {
  [KapsHTTPS fetch:url
            method:@"GET"
           headers:nil
              body:nil
        clientCert:certPath
               key:keyPath
           timeout:CHECK_TIMEOUT_MS
        completion:^(KapsHTTPSResult *result) {
          [self setResult:result];
          NSLog(@"Kaps network check %@: %@ %@ %ld ms", name, result.errorCode, result.tlsVersion, result.elapsedMs);
          done();
        }];
}

@end

@interface KapsNetworkService ()
- (void)loadChecks;
- (void)runFrom:(NSUInteger)index;
- (void)save;
- (void)changed;
@end

@implementation KapsNetworkService

@synthesize checks, lastChecked;

- (id)initWithServices:(KapsCoreServices *)services stateDirectory:(NSString *)directory {
  if ((self = [super init])) {
    stateFile = [[directory stringByAppendingPathComponent:@"last-check.plist"] retain];
    [self loadChecks];
    NSDictionary *saved = [NSDictionary dictionaryWithContentsOfFile:stateFile];
    lastChecked = [[saved objectForKey:@"checked"] retain];
    NSDictionary *results = [saved objectForKey:@"results"];
    for (KapsNetworkCheck *check in checks) [check restoreState:[results objectForKey:check.name]];
  }
  return self;
}

- (void)dealloc {
  [stateFile release];
  [checks release];
  [lastChecked release];
  [super dealloc];
}

/* The endpoints: Open-Meteo, then those in kaps.conf on the iPod. */
- (void)loadChecks {
  NSString *dir = @KAPS_CONFIG_DIR;
  NSData *text = [NSData dataWithContentsOfFile:[dir stringByAppendingPathComponent:@KAPS_CONFIG_FILE]];
  kaps_config *config = calloc(1, sizeof *config);
  kaps_check *found = calloc(8, sizeof *found);
  NSMutableArray *list = [NSMutableArray array];
  if (config && found) {
    kaps_config_parse([text bytes], [text length], config);
    size_t n = kaps_config_checks(config, KAPS_CONFIG_DIR, found, 8);
    for (size_t i = 0; i < n; i++) [list addObject:[[[KapsNetworkCheck alloc] initWithCheck:&found[i]] autorelease]];
  }
  free(config);
  free(found);
  [checks release];
  checks = [list copy];
}

- (void)start {
  running = YES;
}

/* A request already under way finishes; no new one starts. */
- (void)stop {
  running = NO;
}

- (BOOL)checking {
  return pending > 0;
}

- (void)checkAll {
  if (!running || pending > 0) return;
  [self loadChecks];
  pending = [checks count];
  for (KapsNetworkCheck *check in checks) [check setChecking];
  [self changed];
  [self runFrom:0];
}

- (void)runFrom:(NSUInteger)index {
  if (index >= [checks count] || !running) {
    pending = 0;
    for (KapsNetworkCheck *check in checks) {
      if (check.checking) [check setResult:nil];
    }
    [lastChecked release];
    lastChecked = [[NSDate date] retain];
    [self save];
    [self changed];
    return;
  }
  KapsNetworkCheck *check = [checks objectAtIndex:index];
  [check runWithCompletion:^{
    pending--;
    [self changed];
    [self runFrom:index + 1];
  }];
}

- (void)save {
  NSMutableDictionary *results = [NSMutableDictionary dictionary];
  for (KapsNetworkCheck *check in checks) {
    NSDictionary *state = [check savedState];
    if (state) [results setObject:state forKey:check.name];
  }
  NSDictionary *saved = [NSDictionary dictionaryWithObjectsAndKeys:lastChecked, @"checked", results, @"results", nil];
  [saved writeToFile:stateFile atomically:YES];
}

- (void)changed {
  [[NSNotificationCenter defaultCenter] postNotificationName:KapsServiceDidChangeNotification object:self];
}

@end
