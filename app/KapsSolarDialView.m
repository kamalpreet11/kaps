#import "KapsSolarDialView.h"

#include <math.h>

#include "solar_dial.h"

/* The knob's dial is 360 pixels across; every length here is the knob's, scaled. */
#define KNOB 360.0f
#define BAND_INNER 141
#define BAND_OUTER 179
#define TICK_INNER 129
#define TICK_OUTER 136
#define HOUR_RADIUS 112
#define MOON_SIZE 190
#define CHIP_BELOW 62
#define HAND_INNER 139
#define LETTER_GAP 1  /* points between letters on the ring */

static CGFloat radians(double degrees) { return (CGFloat)(degrees * M_PI / 180); }

static UIColor *rgb(int r, int g, int b) { return [UIColor colorWithRed:r / 255.0f green:g / 255.0f blue:b / 255.0f alpha:1]; }

/* The point `radius` out from `centre` at a dial angle (clockwise from the top). */
static CGPoint point_at(CGPoint centre, CGFloat radius, double angle) {
  return CGPointMake(centre.x + radius * sinf(radians(angle)), centre.y - radius * cosf(radians(angle)));
}

typedef enum { SPAN_AFTER, SPAN_BEFORE, SPAN_CENTRED } span_kind;

@implementation KapsSolarDialView

- (id)initWithFrame:(CGRect)frame {
  if ((self = [super initWithFrame:frame])) {
    self.opaque = NO;
    self.backgroundColor = [UIColor clearColor];
    self.userInteractionEnabled = NO;
    NSString *path = [[[NSBundle mainBundle] bundlePath] stringByAppendingPathComponent:@"glance/moon.png"];
    moon = [[UIImage alloc] initWithContentsOfFile:path];
    phase = NAN;
  }
  return self;
}

- (void)dealloc {
  [moon release];
  [band release];
  [city release];
  [super dealloc];
}

- (void)showSunrise:(long)aSunrise
             sunset:(long)aSunset
              phase:(double)aPhase
          utcOffset:(long)anOffset
               city:(NSString *)aCity
                now:(long)aNow {
  sunrise = aSunrise;
  sunset = aSunset;
  phase = aPhase;
  utcOffset = anOffset;
  now = aNow;
  if (aCity != city) {
    [city release];
    city = [aCity copy];
  }
  [self setNeedsDisplay];
}

- (CGFloat)scale {
  return self.bounds.size.width / KNOB;
}

/* The ring of sky, painted once per day's times: every pixel of the band takes
 * the colour of its own moment, and the band's two edges are feathered. */
- (UIImage *)bandForSunrise:(double)riseAngle sunset:(double)setAngle hasSun:(BOOL)hasSun {
  if (band != nil && bandHasSun == hasSun && bandSunrise == riseAngle && bandSunset == setAngle &&
      CGSizeEqualToSize(band.size, self.bounds.size)) {
    return band;
  }
  CGFloat screen = [UIScreen mainScreen].scale;
  size_t side = (size_t)(self.bounds.size.width * screen);
  CGFloat k = side / KNOB, middle = side / 2.0f;
  CGFloat inner = BAND_INNER * k, outer = BAND_OUTER * k;
  uint8_t *pixels = calloc(side * side, 4);
  if (pixels == NULL) return nil;
  for (size_t y = 0; y < side; y++) {
    for (size_t x = 0; x < side; x++) {
      CGFloat dx = x + 0.5f - middle, dy = y + 0.5f - middle;
      CGFloat r = sqrtf(dx * dx + dy * dy);
      CGFloat cover = MIN(r - inner, outer - r) + 0.5f;
      if (cover <= 0) continue;
      if (cover > 1) cover = 1;
      double angle = atan2(dx, -dy) * 180 / M_PI;
      kaps_rgb sky = kaps_dial_sky(angle < 0 ? angle + 360 : angle, riseAngle, setAngle, hasSun);
      uint8_t *p = pixels + (y * side + x) * 4; /* premultiplied RGBA */
      p[0] = (uint8_t)(sky.r * cover);
      p[1] = (uint8_t)(sky.g * cover);
      p[2] = (uint8_t)(sky.b * cover);
      p[3] = (uint8_t)(255 * cover);
    }
  }
  CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
  CGContextRef bitmap = CGBitmapContextCreate(pixels, side, side, 8, side * 4, space, kCGImageAlphaPremultipliedLast);
  CGImageRef image = bitmap ? CGBitmapContextCreateImage(bitmap) : NULL;
  [band release];
  band = image ? [[UIImage alloc] initWithCGImage:image scale:screen orientation:UIImageOrientationUp] : nil;
  if (image) CGImageRelease(image);
  if (bitmap) CGContextRelease(bitmap);
  CGColorSpaceRelease(space);
  free(pixels);
  bandSunrise = riseAngle;
  bandSunset = setAngle;
  bandHasSun = hasSun;
  return band;
}

/* Writes `text` along the ring, one letter at a time, each turned to stand on
 * the circle. On the lower half the letters stand on the inside, so the words
 * still read left to right. */
- (void)drawText:(NSString *)text
            font:(UIFont *)font
          colour:(UIColor *)colour
            kind:(span_kind)kind
           angle:(double)angle
          radius:(CGFloat)radius
          centre:(CGPoint)centre {
  NSUInteger count = [text length];
  if (count == 0) return;
  CGFloat widths[64];
  if (count > 64) count = 64;
  CGFloat total = 0;
  for (NSUInteger i = 0; i < count; i++) {
    widths[i] = [[text substringWithRange:NSMakeRange(i, 1)] sizeWithFont:font].width;
    total += widths[i] + (i ? LETTER_GAP : 0);
  }
  double perPoint = 180 / (M_PI * radius); /* degrees one point of ring covers */
  double width = total * perPoint;
  kaps_dial_span span = kind == SPAN_AFTER    ? kaps_dial_span_after(angle, width)
                        : kind == SPAN_BEFORE ? kaps_dial_span_before(angle, width)
                                              : kaps_dial_span_centred(angle, width);
  CGContextRef c = UIGraphicsGetCurrentContext();
  [colour set];
  CGFloat height = font.lineHeight;
  CGFloat along = 0;
  for (NSUInteger i = 0; i < count; i++) {
    double offset = (along + widths[i] / 2) * perPoint;
    double at = span.flipped ? span.to - offset : span.from + offset;
    CGContextSaveGState(c);
    CGContextTranslateCTM(c, centre.x, centre.y);
    CGContextRotateCTM(c, radians(at) + (span.flipped ? (CGFloat)M_PI : 0));
    [[text substringWithRange:NSMakeRange(i, 1)]
        drawAtPoint:CGPointMake(-widths[i] / 2, (span.flipped ? radius : -radius) - height / 2)
           withFont:font];
    CGContextRestoreGState(c);
    along += widths[i] + LETTER_GAP;
  }
}

/* A dark rounded plate with one line of text centred on it. */
- (void)drawPlate:(NSString *)text font:(UIFont *)font centre:(CGPoint)centre maxWidth:(CGFloat)maxWidth padding:(CGFloat)padding {
  CGSize size = [text sizeWithFont:font];
  CGFloat width = MIN(size.width, maxWidth - 2 * padding) + 2 * padding;
  CGFloat height = size.height + 4;
  CGRect plate = CGRectMake(roundf(centre.x - width / 2) + 0.5f, roundf(centre.y - height / 2) + 0.5f, roundf(width), roundf(height));
  UIBezierPath *path = [UIBezierPath bezierPathWithRoundedRect:plate cornerRadius:height / 2];
  [rgb(0x12, 0x15, 0x1c) setFill];
  [path fill];
  [rgb(0x3a, 0x40, 0x50) setStroke];
  path.lineWidth = 1;
  [path stroke];
  [[UIColor whiteColor] set];
  [text drawInRect:CGRectMake(plate.origin.x + padding, plate.origin.y + 2, plate.size.width - 2 * padding, size.height)
            withFont:font
       lineBreakMode:UILineBreakModeTailTruncation
           alignment:UITextAlignmentCenter];
}

/* The moon's picture with its unlit side shaded. The shadow's inner edge is
 * half an ellipse: it meets the dark limb at full and the lit limb at new. */
- (void)drawMoonAt:(CGPoint)centre radius:(CGFloat)radius {
  CGContextRef c = UIGraphicsGetCurrentContext();
  CGRect disc = CGRectMake(centre.x - radius, centre.y - radius, 2 * radius, 2 * radius);
  [[UIColor colorWithWhite:0.25f alpha:1] setStroke];
  CGContextSetLineWidth(c, 1);
  CGContextStrokeEllipseInRect(c, CGRectInset(disc, -1.5f, -1.5f));

  CGContextSaveGState(c);
  CGContextAddEllipseInRect(c, disc);
  CGContextClip(c);
  if (moon != nil) {
    CGContextSetInterpolationQuality(c, kCGInterpolationHigh);
    [moon drawInRect:disc];
  } else {
    [[UIColor colorWithWhite:0.7f alpha:1] setFill];
    CGContextFillRect(c, disc);
  }
  if (!isnan(phase)) {
    CGFloat lit = kaps_dial_lit_percent(phase) / 100.0f;
    CGFloat dark = kaps_dial_waxing(phase) ? -1 : 1; /* the side the shadow is on */
    CGMutablePathRef shadow = CGPathCreateMutable();
    int steps = 48;
    for (int i = 0; i <= steps; i++) { /* down the dark limb */
      CGFloat y = -radius + 2 * radius * i / steps;
      CGFloat x = dark * sqrtf(MAX(0, radius * radius - y * y));
      if (i == 0) CGPathMoveToPoint(shadow, NULL, centre.x + x, centre.y + y);
      else CGPathAddLineToPoint(shadow, NULL, centre.x + x, centre.y + y);
    }
    for (int i = steps; i >= 0; i--) { /* back up the shadow's inner edge */
      CGFloat y = -radius + 2 * radius * i / steps;
      CGFloat x = dark * (2 * lit - 1) * sqrtf(MAX(0, radius * radius - y * y));
      CGPathAddLineToPoint(shadow, NULL, centre.x + x, centre.y + y);
    }
    CGPathCloseSubpath(shadow);
    CGContextAddPath(c, shadow);
    CGContextSetRGBFillColor(c, 0.016f, 0.024f, 0.04f, 0.9f);
    CGContextFillPath(c);
    CGPathRelease(shadow);
  }
  CGContextRestoreGState(c);
}

- (void)drawRect:(CGRect)rect {
  CGContextRef c = UIGraphicsGetCurrentContext();
  CGFloat k = [self scale];
  CGPoint centre = CGPointMake(self.bounds.size.width / 2, self.bounds.size.height / 2);
  BOOL hasSun = sunrise != 0 && sunset != 0;
  double riseAngle = hasSun ? kaps_dial_angle(sunrise, utcOffset) : 0;
  double setAngle = hasSun ? kaps_dial_angle(sunset, utcOffset) : 0;
  double hand = kaps_dial_angle(now, utcOffset);

  [[UIColor blackColor] setFill];
  CGContextFillEllipseInRect(c, self.bounds);
  [[self bandForSunrise:riseAngle sunset:setAngle hasSun:hasSun] drawAtPoint:CGPointZero];

  for (int hour = 0; hour < 24; hour++) {
    BOOL major = hour % 6 == 0;
    [(major ? rgb(0xc9, 0xce, 0xd9) : rgb(0x5b, 0x62, 0x74)) setStroke];
    CGContextSetLineWidth(c, major ? 1.5f : 1);
    CGPoint a = point_at(centre, TICK_INNER * k, hour * 15), b = point_at(centre, TICK_OUTER * k, hour * 15);
    CGContextMoveToPoint(c, a.x, a.y);
    CGContextAddLineToPoint(c, b.x, b.y);
    CGContextStrokePath(c);
  }

  UIFont *small = [UIFont systemFontOfSize:12];
  [rgb(0xb9, 0xbf, 0xcc) set];
  for (int hour = 0; hour < 24; hour += 6) {
    if (!kaps_dial_hour_shows(hour, hand)) continue;
    NSString *text = [NSString stringWithFormat:@"%02d", hour];
    CGSize size = [text sizeWithFont:small];
    CGPoint at = point_at(centre, HOUR_RADIUS * k, hour * 15);
    [text drawAtPoint:CGPointMake(roundf(at.x - size.width / 2), roundf(at.y - size.height / 2)) withFont:small];
  }

  [self drawMoonAt:centre radius:roundf(MOON_SIZE * k / 2)];

  /* The words on the ring. */
  char text[40];
  CGFloat ring = (BAND_OUTER + BAND_INNER) / 2.0f * k;
  UIFont *ringFont = [UIFont boldSystemFontOfSize:11];
  UIColor *ink = rgb(0x0d, 0x22, 0x38);
  kaps_dial_phase_label(phase, text, sizeof text);
  [self drawText:[NSString stringWithUTF8String:text] font:ringFont colour:rgb(0xd7, 0xdb, 0xe4) kind:SPAN_CENTRED angle:0 radius:ring centre:centre];
  if (hasSun) {
    kaps_dial_event_label("SUNRISE", sunrise, utcOffset, text, sizeof text);
    [self drawText:[NSString stringWithUTF8String:text] font:ringFont colour:ink kind:SPAN_AFTER angle:riseAngle radius:ring centre:centre];
    kaps_dial_event_label("SUNSET", sunset, utcOffset, text, sizeof text);
    [self drawText:[NSString stringWithUTF8String:text] font:ringFont colour:ink kind:SPAN_BEFORE angle:setAngle radius:ring centre:centre];
  }

  /* The hand, and the time beside it. */
  [rgb(0xE2, 0x4B, 0x4A) setStroke];
  CGContextSetLineWidth(c, 2.5f);
  CGContextSetLineCap(c, kCGLineCapRound);
  CGPoint a = point_at(centre, HAND_INNER * k, hand), b = point_at(centre, self.bounds.size.width / 2 - 1, hand);
  CGContextMoveToPoint(c, a.x, a.y);
  CGContextAddLineToPoint(c, b.x, b.y);
  CGContextStrokePath(c);
  kaps_dial_time_label(now, utcOffset, text, sizeof text);
  [self drawPlate:[NSString stringWithUTF8String:text] font:[UIFont systemFontOfSize:11] centre:point_at(centre, HOUR_RADIUS * k, hand) maxWidth:60 padding:7];

  if ([city length]) {
    [self drawPlate:city font:[UIFont systemFontOfSize:12] centre:CGPointMake(centre.x, centre.y + CHIP_BELOW * k) maxWidth:MOON_SIZE * k padding:10];
  }
}

@end
