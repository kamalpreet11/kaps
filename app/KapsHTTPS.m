#import "KapsHTTPS.h"

#include <dispatch/dispatch.h>

#include "https.h"

@interface KapsHTTPSResult ()
- (id)initWithResult:(const kaps_https_result *)result;
@end

@implementation KapsHTTPSResult

@synthesize errorCode, message, status, body, tlsVersion, cipher, elapsedMs;

- (id)initWithResult:(const kaps_https_result *)r {
  if ((self = [super init])) {
    errorCode = [[NSString alloc] initWithUTF8String:kaps_net_error_code(r->error)];
    message = [[NSString alloc] initWithUTF8String:kaps_net_error_text(r->error)];
    status = r->status;
    body = [[NSData alloc] initWithBytes:r->body.data length:r->body.len];
    tlsVersion = [[NSString alloc] initWithUTF8String:r->tls_version];
    cipher = [[NSString alloc] initWithUTF8String:r->cipher];
    elapsedMs = r->elapsed_ms;
  }
  return self;
}

- (void)dealloc {
  [errorCode release];
  [message release];
  [body release];
  [tlsVersion release];
  [cipher release];
  [super dealloc];
}

- (BOOL)ok {
  return [errorCode isEqualToString:@"ok"];
}

@end

@implementation KapsHTTPS

static dispatch_queue_t network_queue(void) {
  static dispatch_queue_t queue;
  static dispatch_once_t once;
  dispatch_once(&once, ^{
    queue = dispatch_queue_create("dev.kaps.network", NULL);
  });
  return queue;
}

+ (NSString *)caBundlePath {
  return [[NSBundle mainBundle] pathForResource:@"cacert" ofType:@"pem"];
}

+ (void)fetch:(NSString *)url
       method:(NSString *)method
      headers:(NSDictionary *)headers
         body:(NSData *)body
   clientCert:(NSString *)certPath
          key:(NSString *)keyPath
      timeout:(int)timeoutMs
   completion:(void (^)(KapsHTTPSResult *result))completion {
  [self fetch:url
           on:network_queue()
       method:method
      headers:headers
         body:body
   clientCert:certPath
          key:keyPath
      timeout:timeoutMs
   completion:completion];
}

+ (void)fetchAlongside:(NSString *)url
       method:(NSString *)method
      headers:(NSDictionary *)headers
         body:(NSData *)body
   clientCert:(NSString *)certPath
          key:(NSString *)keyPath
      timeout:(int)timeoutMs
   completion:(void (^)(KapsHTTPSResult *result))completion {
  [self fetch:url
           on:dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0)
       method:method
      headers:headers
         body:body
   clientCert:certPath
          key:keyPath
      timeout:timeoutMs
   completion:completion];
}

+ (void)fetch:(NSString *)url
           on:(dispatch_queue_t)queue
       method:(NSString *)method
      headers:(NSDictionary *)headers
         body:(NSData *)body
   clientCert:(NSString *)certPath
          key:(NSString *)keyPath
      timeout:(int)timeoutMs
   completion:(void (^)(KapsHTTPSResult *result))completion {
  /* Copies everything the background block needs, so nothing is shared. */
  NSString *ca = [[self caBundlePath] copy];
  url = [url copy];
  method = [method copy];
  headers = [headers copy];
  body = [body copy];
  certPath = [certPath copy];
  keyPath = [keyPath copy];
  completion = [completion copy];
  dispatch_async(queue, ^{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSUInteger count = [headers count];
    kaps_http_header *list = count ? calloc(count, sizeof *list) : NULL;
    NSUInteger i = 0;
    for (NSString *name in headers) {
      list[i].name = [name UTF8String];
      list[i].value = [[headers objectForKey:name] UTF8String];
      i++;
    }
    kaps_https_request request;
    memset(&request, 0, sizeof request);
    request.method = method ? [method UTF8String] : NULL;
    request.url = [url UTF8String];
    request.headers = list;
    request.header_count = count;
    request.body = [body bytes];
    request.body_len = [body length];
    request.tls.ca_file = [ca fileSystemRepresentation];
    request.tls.cert_file = certPath ? [certPath fileSystemRepresentation] : NULL;
    request.tls.key_file = keyPath ? [keyPath fileSystemRepresentation] : NULL;
    request.tls.timeout_ms = timeoutMs;

    kaps_https_result raw;
    kaps_https_fetch(&request, &raw);
    KapsHTTPSResult *result = [[KapsHTTPSResult alloc] initWithResult:&raw];
    kaps_https_result_free(&raw);
    free(list);

    dispatch_async(dispatch_get_main_queue(), ^{
      completion(result);
      [result release];
      [completion release];
    });
    [ca release];
    [url release];
    [method release];
    [headers release];
    [body release];
    [certPath release];
    [keyPath release];
    [pool release];
  });
}

@end
