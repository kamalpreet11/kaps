#import <Foundation/Foundation.h>

#import "KapsServices.h"

/* One endpoint's latest check. */
@interface KapsNetworkCheck : NSObject {
  NSString *name;
  NSString *url;
  NSString *certPath;
  NSString *keyPath;
  BOOL checking;
  NSString *errorCode; /* nil until checked */
  NSString *message;
  NSString *tlsVersion;
  NSInteger status;
  long elapsedMs;
}
@property (nonatomic, readonly) NSString *name;
@property (nonatomic, readonly) NSString *url;
@property (nonatomic, readonly) BOOL usesClientCert;
@property (nonatomic, readonly) BOOL checking;
@property (nonatomic, readonly) NSString *errorCode;
@property (nonatomic, readonly) NSString *message;
@property (nonatomic, readonly) NSString *tlsVersion;
@property (nonatomic, readonly) NSInteger status;
@property (nonatomic, readonly) long elapsedMs;
@end

/* The network core service: checks that each configured endpoint can be
 * reached over TLS (Open-Meteo, and whatever kaps.conf on the iPod lists).
 * The latest results are kept in the service's state folder. */
@interface KapsNetworkService : NSObject <KapsService> {
  NSString *stateFile;
  NSArray *checks;
  NSDate *lastChecked;
  NSUInteger pending;
  BOOL running;
}
@property (nonatomic, readonly) NSArray *checks; /* KapsNetworkCheck */
@property (nonatomic, readonly) NSDate *lastChecked;
@property (nonatomic, readonly) BOOL checking;

/* Rereads kaps.conf, then checks every endpoint one after another. Does
 * nothing while the service is stopped or a check is under way. */
- (void)checkAll;
@end
