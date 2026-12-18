#import "KapsLightSensor.h"

#include <dlfcn.h>

/* From IOKit's private HID headers. The light sensor is HID usage page 0xff00, usage 4. */
#define ALS_USAGE_PAGE 0xff00
#define ALS_USAGE 4
#define EVENT_TYPE_AMBIENT_LIGHT 12
#define EVENT_FIELD_AMBIENT_LIGHT_LEVEL (EVENT_TYPE_AMBIENT_LIGHT << 16)
#define REPORT_INTERVAL_US 500000

typedef void (*hid_callback)(void *target, void *refcon, void *service, void *event);
typedef void *(*system_create_fn)(CFAllocatorRef);
typedef CFArrayRef (*copy_services_fn)(void *, CFDictionaryRef, void *, void *, void *, void *);
typedef Boolean (*service_set_property_fn)(void *, CFStringRef, CFTypeRef);
typedef Boolean (*system_open_fn)(void *, hid_callback, void *, void *, void *);
typedef uint32_t (*event_get_type_fn)(void *);
typedef CFIndex (*event_get_integer_fn)(void *, uint32_t);

@interface KapsLightSensor ()
- (void)setLevel:(float)value;
@end

static event_get_type_fn event_get_type;
static event_get_integer_fn event_get_integer;

static void on_hid_event(void *target, void *refcon, void *service, void *event) {
  if (event_get_type(event) != EVENT_TYPE_AMBIENT_LIGHT) return;
  [(KapsLightSensor *)target setLevel:(float)event_get_integer(event, EVENT_FIELD_AMBIENT_LIGHT_LEVEL)];
}

static CFNumberRef number(int value) { return CFNumberCreate(NULL, kCFNumberIntType, &value); }

@implementation KapsLightSensor

@synthesize lux, available;

- (id)init {
  if ((self = [super init])) lux = -1;
  return self;
}

- (void)setLevel:(float)value {
  lux = value;
}

- (BOOL)start {
  if (available) return YES;
  void *iokit = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_LAZY);
  system_create_fn system_create = (system_create_fn)dlsym(iokit, "IOHIDEventSystemCreate");
  copy_services_fn copy_services = (copy_services_fn)dlsym(iokit, "IOHIDEventSystemCopyMatchingServices");
  service_set_property_fn set_property = (service_set_property_fn)dlsym(iokit, "IOHIDServiceSetProperty");
  system_open_fn system_open = (system_open_fn)dlsym(iokit, "IOHIDEventSystemOpen");
  event_get_type = (event_get_type_fn)dlsym(iokit, "IOHIDEventGetType");
  event_get_integer = (event_get_integer_fn)dlsym(iokit, "IOHIDEventGetIntegerValue");
  if (!system_create || !copy_services || !set_property || !system_open || !event_get_type || !event_get_integer) {
    NSLog(@"Kaps: light sensor calls not found, dimming falls back to night hours");
    return NO;
  }

  system = system_create(kCFAllocatorDefault);
  if (system == NULL) return NO;

  CFNumberRef page = number(ALS_USAGE_PAGE), usage = number(ALS_USAGE);
  const void *keys[] = {CFSTR("PrimaryUsagePage"), CFSTR("PrimaryUsage")};
  const void *values[] = {page, usage};
  CFDictionaryRef matching = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
                                                &kCFTypeDictionaryValueCallBacks);
  CFArrayRef services = copy_services(system, matching, NULL, NULL, NULL, NULL);
  CFRelease(matching);
  CFRelease(page);
  CFRelease(usage);
  if (services == NULL || CFArrayGetCount(services) == 0) {
    NSLog(@"Kaps: no light sensor found, dimming falls back to night hours");
    if (services) CFRelease(services);
    return NO;
  }

  CFNumberRef interval = number(REPORT_INTERVAL_US);
  set_property((void *)CFArrayGetValueAtIndex(services, 0), CFSTR("ReportInterval"), interval);
  CFRelease(interval);
  CFRelease(services);

  available = system_open(system, on_hid_event, self, NULL, NULL);
  NSLog(@"Kaps: light sensor %@", available ? @"open" : @"failed to open");
  return available;
}

@end
