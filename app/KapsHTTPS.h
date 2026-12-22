#import <Foundation/Foundation.h>

/* The outcome of one HTTPS request (lib/kaps/https.c). */
@interface KapsHTTPSResult : NSObject {
  NSString *errorCode;
  NSString *message;
  NSInteger status;
  NSData *body;
  NSString *tlsVersion;
  NSString *cipher;
  long elapsedMs;
}
@property (nonatomic, readonly) BOOL ok;
@property (nonatomic, readonly) NSString *errorCode; /* "ok", "timeout", "cert-untrusted", ... */
@property (nonatomic, readonly) NSString *message;   /* the error in plain words */
@property (nonatomic, readonly) NSInteger status;
@property (nonatomic, readonly) NSData *body;
@property (nonatomic, readonly) NSString *tlsVersion;
@property (nonatomic, readonly) NSString *cipher;
@property (nonatomic, readonly) long elapsedMs;
@end

/* HTTPS through Kaps's own TLS stack. Requests run one at a time on a
 * background queue, except those sent alongside it; the completion block runs
 * on the main thread. */
@interface KapsHTTPS : NSObject

/* The CA bundle inside the app. */
+ (NSString *)caBundlePath;

+ (void)fetch:(NSString *)url
       method:(NSString *)method
      headers:(NSDictionary *)headers
         body:(NSData *)body
   clientCert:(NSString *)certPath
          key:(NSString *)keyPath
      timeout:(int)timeoutMs
   completion:(void (^)(KapsHTTPSResult *result))completion;

/* The same, without waiting for other requests or making them wait: for one
 * that may take minutes. */
+ (void)fetchAlongside:(NSString *)url
                method:(NSString *)method
               headers:(NSDictionary *)headers
                  body:(NSData *)body
            clientCert:(NSString *)certPath
                   key:(NSString *)keyPath
               timeout:(int)timeoutMs
            completion:(void (^)(KapsHTTPSResult *result))completion;

@end
