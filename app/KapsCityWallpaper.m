#import "KapsCityWallpaper.h"

#import <OpenGLES/EAGL.h>
#import <OpenGLES/EAGLDrawable.h>
#import <OpenGLES/ES1/gl.h>
#import <OpenGLES/ES1/glext.h>
#import <QuartzCore/QuartzCore.h>

#import "KapsHomeView.h"
#import "KapsWeatherService.h"

#include <math.h>
#include <notify.h>
#include <string.h>
#include <time.h>

#include "city_scene.h"
#include "forecast_text.h"
#include "json.h"
#include "weather.h"

/* The iPod's graphics chip wants textures whose sides are powers of two; a
 * 320 by 480 picture sits in the top left corner of a 512 by 512 one. */
#define SHEET 512
#define MAX_CARS 24
#define MAX_STILL 32
#define MAX_CLOUD_SHAPES 32
#define STARS 60
#define MAX_TRAIN_LINES 24
#define SUN_RADIUS 13
#define MOON_RADIUS 13

typedef enum { AS_CUTOUT, AS_PACKED, AS_MASK } texture_kind;

typedef struct {
  GLuint name;
  GLfloat across, down; /* the share of the texture the picture fills */
} city_texture;

typedef struct {
  GLfloat x, y, w, h;
} city_rect;

typedef struct {
  city_rect on_sheet; /* where its drawing is on the sprite sheet */
  city_rect at;       /* where it stands on the screen */
  int id, direction;
  double head, twin;
} city_mover;


/* Everything one view of the city needs. Loaded when first shown and kept for as long as
 * the wallpaper's view lives: the textures are in its drawing context and go with it. */
typedef struct {
  BOOL loaded;
  const char *folder; /* "portrait" or "landscape" */
  kaps_json *json;    /* kept for the pets' places, read when the pet changes */
  /* Where the strip and the clock sit in this view. */
  GLfloat clock_size, clock_tall, clock_base;
  kaps_city_card card; /* the forecast card when open: where it is and where its rows are */
  double pet_right;    /* where the pets' drawings end: the card stands beside them where it can */
  double name_w;       /* how wide the city's name is drawn on the card's tab */
  GLfloat width, height, skyline, vanish_x, vanish_y;
  kaps_city_times times;
  city_texture colour, lights, strings, front, road, rain, snow, snow_night, movers, clouds, pet, sky;
  BOOL have_rain, have_snow, have_snow_night, have_pet;
  char pet_name[16];
  city_rect strings_at, front_at;
  city_mover train, cars[MAX_CARS], still[MAX_STILL];
  /* The train as a solid: where each of its lines to the vanishing point enters and leaves its front face, and how deep its tail is. */
  GLfloat train_lines[MAX_TRAIN_LINES][4];
  int train_line_count;
  double train_far;
  city_rect sun, glow, moons[8];
  int moon_count;
  int car_count, still_count;
  city_rect cloud_shapes[MAX_CLOUD_SHAPES];
  int cloud_shape_count;
  city_rect pet_on_sheet, pet_at; /* the chosen pet, resting on the cushion */
  struct {
    kaps_city_panel shows;
    GLfloat corners[8]; /* top left, top right, bottom left, bottom right */
    city_texture face;
    char text[8];
    double colour[3];
  } boards[2];
  int board_count;
  GLfloat stars[STARS * 2];
  city_texture clock;
  GLfloat clock_w, clock_h;
  city_texture strip;
  city_texture ticker; /* the conditions line, drawn once and scrolled */
  GLfloat ticker_w, ticker_h;
} city_scene;

static city_scene scenes[2] = {{.folder = "portrait"}, {.folder = "landscape"}};
static city_scene *scene = &scenes[0]; /* the view being shown */

/* The forecast card: glass holding the city's name and the ticker, and a week that slides up. */
#define STRIP_DAYS 7
#define NAME_SIZE 15 /* the city's name on the card's tab */
static GLfloat slot_x(int day);

static NSString *scene_file(NSString *name) {
  NSString *folder = [NSString stringWithFormat:@"wallpapers/city/%s", scene->folder];
  return [[[NSBundle mainBundle] bundlePath] stringByAppendingPathComponent:[folder stringByAppendingPathComponent:name]];
}

/* Where a day's icon is centred, within the card's own picture. */
static GLfloat slot_x(int day) { return (GLfloat)(kaps_city_card_slot(&scene->card, day) - scene->card.x); }

/* Developer builds leave a note when a view can't be loaded, for the Mac to read. */
static void note_failure(NSString *what) {
#ifdef KAPS_DEV
  NSString *note = [NSString stringWithFormat:@"%s: %@ (OpenGL error 0x%x)\n", scene->folder, what, glGetError()];
  [note writeToFile:@"/var/mobile/Library/Caches/kaps-city-error.txt" atomically:YES encoding:NSUTF8StringEncoding error:NULL];
#endif
}

/* The same repeatable scatter as the scene's rules use. */
static double scatter(int i, int n) {
  double x = sin(i * 127.1 + n * 311.7) * 43758.5453;
  return x - floor(x);
}

#ifdef KAPS_DEV
/* Developer builds: `kaps-notify dev.kaps.city <number>` over SSH shows another
 * moment without waiting for it. The number is the minute of the day (0 to 1439)
 * plus 10000 times one more than the weather kind; 0 goes back to the real moment. */
static int dev_token = -1;
static uint64_t dev_moment(void) {
  uint64_t state = 0;
  if (dev_token == -1) notify_register_check("dev.kaps.city", &dev_token);
  if (dev_token != -1) notify_get_state(dev_token, &state);
  return state;
}
#endif

/* --- reading scene.json --------------------------------------------------- */

static void read_colour(const kaps_json *array, double out[3]) {
  for (int i = 0; i < 3; i++) out[i] = kaps_json_number(kaps_json_at(array, i), 0);
}

static void read_moment(const kaps_json *moment, kaps_city_moment *out) {
  read_colour(kaps_json_get(moment, "ambient"), out->ambient);
  read_colour(kaps_json_get(moment, "sky_top"), out->sky_top);
  read_colour(kaps_json_get(moment, "sky_horizon"), out->sky_horizon);
  out->lights = kaps_json_number(kaps_json_get(moment, "lights"), 0);
}

/* [x, y, w, h] on a sprite sheet. */
static city_rect read_rect(const kaps_json *array) {
  city_rect rect = {(GLfloat)kaps_json_number(kaps_json_at(array, 0), 0), (GLfloat)kaps_json_number(kaps_json_at(array, 1), 0),
                    (GLfloat)kaps_json_number(kaps_json_at(array, 2), 0), (GLfloat)kaps_json_number(kaps_json_at(array, 3), 0)};
  return rect;
}

/* [x0, y0, x1, y1] on the screen, kept as a place and a size. */
static city_rect read_box(const kaps_json *array) {
  city_rect box = read_rect(array);
  box.w -= box.x;
  box.h -= box.y;
  return box;
}

static void read_mover(const kaps_json *entry, city_mover *out) {
  out->on_sheet = read_rect(kaps_json_get(entry, "rect"));
  out->at = read_box(kaps_json_get(entry, "box"));
  out->id = (int)kaps_json_number(kaps_json_get(entry, "id"), 0);
  out->direction = (int)kaps_json_number(kaps_json_get(entry, "direction"), 1);
  out->head = kaps_json_number(kaps_json_get(entry, "head"), 0);
  out->twin = kaps_json_number(kaps_json_get(entry, "twin"), 0);
}

static BOOL load_description(void) {
  NSData *data = [NSData dataWithContentsOfFile:scene_file(@"scene.json")];
  if (data == nil) return NO;
  char reason[64];
  kaps_json *root = kaps_json_parse([data bytes], [data length], reason, sizeof reason);
  if (root == NULL) return NO;
  const kaps_json *times = kaps_json_get(root, "times");
  if (kaps_json_type_of(times) != KAPS_JSON_OBJECT) {
    kaps_json_free(root);
    return NO;
  }
  scene->width = (GLfloat)kaps_json_number(kaps_json_at(kaps_json_get(root, "size"), 0), 320);
  scene->height = (GLfloat)kaps_json_number(kaps_json_at(kaps_json_get(root, "size"), 1), 480);
  scene->skyline = (GLfloat)kaps_json_number(kaps_json_get(root, "skyline"), 0.44) * scene->height;
  scene->vanish_x = (GLfloat)kaps_json_number(kaps_json_at(kaps_json_get(root, "vanish"), 0), 100);
  scene->vanish_y = (GLfloat)kaps_json_number(kaps_json_at(kaps_json_get(root, "vanish"), 1), 200);
  read_moment(kaps_json_get(times, "day"), &scene->times.day);
  read_moment(kaps_json_get(times, "golden"), &scene->times.golden);
  read_moment(kaps_json_get(times, "blue"), &scene->times.blue);
  read_moment(kaps_json_get(times, "night"), &scene->times.night);
  scene->strings_at = read_box(kaps_json_get(kaps_json_get(root, "strings"), "box"));
  scene->front_at = read_box(kaps_json_get(root, "front_box"));
  read_mover(kaps_json_get(root, "train"), &scene->train);
  const kaps_json *cars = kaps_json_get(root, "cars"), *still = kaps_json_get(root, "still"), *clouds = kaps_json_get(root, "clouds");
  scene->car_count = (int)fmin(MAX_CARS, kaps_json_count(cars));
  for (int i = 0; i < scene->car_count; i++) read_mover(kaps_json_at(cars, i), &scene->cars[i]);
  scene->still_count = (int)fmin(MAX_STILL, kaps_json_count(still));
  for (int i = 0; i < scene->still_count; i++) read_mover(kaps_json_at(still, i), &scene->still[i]);
  scene->cloud_shape_count = (int)fmin(MAX_CLOUD_SHAPES, kaps_json_count(clouds));
  for (int i = 0; i < scene->cloud_shape_count; i++) scene->cloud_shapes[i] = read_rect(kaps_json_at(clouds, i));
  const kaps_json *boards = kaps_json_get(root, "billboards");
  scene->board_count = (int)fmin(2, kaps_json_count(boards));
  for (int i = 0; i < scene->board_count; i++) {
    const kaps_json *board = kaps_json_at(boards, i), *quad = kaps_json_get(board, "quad");
    const char *shows = kaps_json_string(kaps_json_get(board, "shows"));
    scene->boards[i].shows = shows != NULL && strcmp(shows, "unread") == 0 ? KAPS_CITY_SHOWS_UNREAD : KAPS_CITY_SHOWS_TEMPERATURE;
    static const int order[4] = {0, 1, 3, 2}; /* the file goes round the panel; a strip wants top left, top right, bottom left, bottom right */
    for (int c = 0; c < 4; c++) {
      scene->boards[i].corners[c * 2] = (GLfloat)kaps_json_number(kaps_json_at(kaps_json_at(quad, order[c]), 0), 0);
      scene->boards[i].corners[c * 2 + 1] = (GLfloat)kaps_json_number(kaps_json_at(kaps_json_at(quad, order[c]), 1), 0);
    }
  }
  const kaps_json *lines = kaps_json_get(kaps_json_get(root, "train"), "lines"), *sky = kaps_json_get(root, "sky"), *moons = kaps_json_get(sky, "moons");
  scene->train_far = kaps_json_number(kaps_json_get(kaps_json_get(root, "train"), "far"), 2);
  scene->train_line_count = (int)fmin(MAX_TRAIN_LINES, kaps_json_count(lines));
  for (int i = 0; i < scene->train_line_count; i++) {
    for (int c = 0; c < 4; c++) scene->train_lines[i][c] = (GLfloat)kaps_json_number(kaps_json_at(kaps_json_at(lines, i), c), 0);
  }
  scene->sun = read_rect(kaps_json_get(sky, "sun"));
  scene->glow = read_rect(kaps_json_get(sky, "glow"));
  scene->moon_count = (int)fmin(8, kaps_json_count(moons));
  for (int i = 0; i < scene->moon_count; i++) scene->moons[i] = read_rect(kaps_json_at(moons, i));
  for (int i = 0; i < STARS; i++) {
    scene->stars[i * 2] = (GLfloat)(scatter(i, 1) * scene->width);
    scene->stars[i * 2 + 1] = (GLfloat)(scatter(i, 2) * scene->height * 0.5);
  }
  scene->json = root;
  /* The forecast card runs the width under the pet, or starts beside the cushion where there is no room under it. */
  const BOOL wide = scene->width > scene->height;
  double pet_right = 0, pet_bottom = 0;
  const kaps_json *pets = kaps_json_get(root, "pets");
  static const char *const names[] = {"cat", "beagle"};
  for (int i = 0; i < 2; i++) {
    const city_rect box = read_box(kaps_json_get(kaps_json_get(kaps_json_get(pets, names[i]), "sleep"), "box"));
    if (box.x + box.w > pet_right) pet_right = box.x + box.w;
    if (box.y + box.h > pet_bottom) pet_bottom = box.y + box.h;
  }
  (void)pet_bottom;
  scene->pet_right = pet_right;
  scene->card = kaps_city_card_of(scene->width, scene->height, pet_right, scene->name_w, 1);
  /* The clock is big and stands high: the tallest towers cross only its foot. */
  scene->clock_size = wide ? 68 : 74;
  scene->clock_tall = wide ? 1.45f : 1.7f;
  scene->clock_base = wide ? 0.335f : 0.292f;
  return YES;
}

/* --- textures --------------------------------------------------------------- */

/* A bitmap as a texture. Cut-outs keep four bytes a pixel, their colour already
 * scaled by how solid it is; packed ones take two; masks keep only how solid. */
static BOOL make_texture(uint8_t *pixels, size_t width, size_t height, texture_kind kind, BOOL smooth, city_texture *out) {
  if (out->name == 0) glGenTextures(1, &out->name);
  glBindTexture(GL_TEXTURE_2D, out->name);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  const size_t count = SHEET * SHEET;
  if (kind == AS_CUTOUT) {
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SHEET, SHEET, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
  } else if (kind == AS_PACKED) {
    uint16_t *packed = (uint16_t *)pixels; /* in place: each pixel shrinks from four bytes to two */
    for (size_t i = 0; i < count; i++) {
      const uint8_t *p = pixels + i * 4;
      packed[i] = (uint16_t)(((p[0] >> 3) << 11) | ((p[1] >> 2) << 5) | (p[2] >> 3));
    }
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, SHEET, SHEET, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, packed);
  } else {
    for (size_t i = 0; i < count; i++) pixels[i] = pixels[i * 4 + 3];
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, SHEET, SHEET, 0, GL_ALPHA, GL_UNSIGNED_BYTE, pixels);
  }
  out->across = (GLfloat)width / SHEET;
  out->down = (GLfloat)height / SHEET;
  return glGetError() == GL_NO_ERROR;
}

/* A drawing surface the size of a texture, its first row at the top. */
static CGContextRef make_bitmap(uint8_t **pixels) {
  *pixels = calloc(SHEET * SHEET, 4);
  if (*pixels == NULL) return NULL;
  CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
  CGContextRef bitmap = CGBitmapContextCreate(*pixels, SHEET, SHEET, 8, SHEET * 4, space, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
  CGColorSpaceRelease(space);
  if (bitmap == NULL) free(*pixels);
  return bitmap;
}

static BOOL load_texture(NSString *name, texture_kind kind, BOOL smooth, city_texture *out) {
  CGImageRef picture = [UIImage imageWithContentsOfFile:scene_file(name)].CGImage;
  if (picture == NULL) {
    note_failure([name stringByAppendingString:@" is missing or unreadable"]);
    return NO;
  }
  size_t width = CGImageGetWidth(picture), height = CGImageGetHeight(picture);
  if (width > SHEET || height > SHEET) {
    note_failure([name stringByAppendingString:@" is bigger than a texture"]);
    return NO;
  }
  uint8_t *pixels;
  CGContextRef bitmap = make_bitmap(&pixels);
  if (bitmap == NULL) return NO;
  /* Core Graphics counts rows from the bottom; the picture goes at the top of the bitmap. */
  CGContextDrawImage(bitmap, CGRectMake(0, SHEET - height, width, height), picture);
  CGContextRelease(bitmap);
  while (glGetError() != GL_NO_ERROR) { /* an old error must not be blamed on this picture */
  }
  BOOL made = make_texture(pixels, width, height, kind, smooth, out);
  free(pixels);
  if (!made) note_failure([name stringByAppendingString:@" could not be made a texture"]);
  return made;
}

static BOOL load_scene(void) {
  if (scene->loaded) return YES;
  if (!load_description()) {
    note_failure(@"scene.json is missing or malformed");
    return NO;
  }
  if (!load_texture(@"colour.png", AS_CUTOUT, NO, &scene->colour) || !load_texture(@"lights.png", AS_PACKED, NO, &scene->lights)) return NO;
  if (!load_texture(@"strings.png", AS_PACKED, NO, &scene->strings) || !load_texture(@"front.png", AS_MASK, NO, &scene->front)) return NO;
  if (!load_texture(@"road.png", AS_MASK, NO, &scene->road) || !load_texture(@"movers.png", AS_CUTOUT, YES, &scene->movers)) return NO;
  if (!load_texture(@"clouds.png", AS_CUTOUT, YES, &scene->clouds) || !load_texture(@"sky.png", AS_CUTOUT, YES, &scene->sky)) return NO;
  /* The wet and snowy versions are extra: without them rain and snow still fall. */
  scene->have_rain = load_texture(@"rain.png", AS_PACKED, NO, &scene->rain);
  scene->have_snow = load_texture(@"snow.png", AS_PACKED, NO, &scene->snow);
  scene->have_snow_night = load_texture(@"snow-night.png", AS_PACKED, NO, &scene->snow_night);
  scene->loaded = YES;
  return YES;
}

/* A new wallpaper view starts with nothing loaded: what an earlier one loaded was in
 * its drawing context, and is gone or going with it. */
static void forget_scenes(void) {
  for (int i = 0; i < 2; i++) {
    const char *folder = scenes[i].folder;
    kaps_json_free(scenes[i].json);
    memset(&scenes[i], 0, sizeof scenes[i]);
    scenes[i].folder = folder;
  }
  scene = &scenes[0];
}

/* The chosen pet: one still drawing of it resting on the cushion. "none" has no drawing. */
static void load_pet(const char *name) {
  if (strcmp(scene->pet_name, name) == 0) return;
  snprintf(scene->pet_name, sizeof scene->pet_name, "%s", name);
  scene->have_pet = NO;
  const kaps_json *resting = kaps_json_get(kaps_json_get(kaps_json_get(scene->json, "pets"), name), "sleep");
  if (kaps_json_type_of(resting) != KAPS_JSON_OBJECT) return;
  if (!load_texture([NSString stringWithFormat:@"%s.png", name], AS_CUTOUT, YES, &scene->pet)) return;
  scene->pet_on_sheet = read_rect(kaps_json_get(resting, "rect"));
  scene->pet_at = read_box(kaps_json_get(resting, "box"));
  scene->have_pet = YES;
}

/* --- drawing pieces --------------------------------------------------------- */

static void set_colour(const double c[3], double strength, double alpha) {
  glColor4f((GLfloat)fmin(1, fmax(0, c[0] * strength)), (GLfloat)fmin(1, fmax(0, c[1] * strength)), (GLfloat)fmin(1, fmax(0, c[2] * strength)),
            (GLfloat)alpha);
}

/* A full-screen layer's part: the screen rectangle `at`, showing the same part of the picture. */
static void draw_part(const city_texture *texture, city_rect at) {
  const GLfloat corners[] = {at.x, at.y, at.x + at.w, at.y, at.x, at.y + at.h, at.x + at.w, at.y + at.h};
  const GLfloat u0 = at.x / SHEET, v0 = at.y / SHEET, u1 = (at.x + at.w) / SHEET, v1 = (at.y + at.h) / SHEET;
  const GLfloat within[] = {u0, v0, u1, v0, u0, v1, u1, v1};
  glBindTexture(GL_TEXTURE_2D, texture->name);
  glVertexPointer(2, GL_FLOAT, 0, corners);
  glTexCoordPointer(2, GL_FLOAT, 0, within);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

/* A sprite: part of a sheet, drawn into the screen rectangle `at`. */
static void draw_sprite(const city_texture *sheet, city_rect on_sheet, city_rect at) {
  const GLfloat corners[] = {at.x, at.y, at.x + at.w, at.y, at.x, at.y + at.h, at.x + at.w, at.y + at.h};
  const GLfloat u0 = on_sheet.x / SHEET, v0 = on_sheet.y / SHEET, u1 = (on_sheet.x + on_sheet.w) / SHEET, v1 = (on_sheet.y + on_sheet.h) / SHEET;
  const GLfloat within[] = {u0, v0, u1, v0, u0, v1, u1, v1};
  glBindTexture(GL_TEXTURE_2D, sheet->name);
  glVertexPointer(2, GL_FLOAT, 0, corners);
  glTexCoordPointer(2, GL_FLOAT, 0, within);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

/* The city again inside `at`, only where a mask says so: this is how the balcony
 * and the trees come back in front of things that moved behind them. The second
 * texture unit multiplies the first by the mask (or by what the mask leaves). */
static void draw_city_again(city_rect at, const city_texture *mask, BOOL where_mask_is_clear, const double ambient[3], double lights, double wet,
                            double white) {
  const GLfloat corners[] = {at.x, at.y, at.x + at.w, at.y, at.x, at.y + at.h, at.x + at.w, at.y + at.h};
  const GLfloat u0 = at.x / SHEET, v0 = at.y / SHEET, u1 = (at.x + at.w) / SHEET, v1 = (at.y + at.h) / SHEET;
  const GLfloat within[] = {u0, v0, u1, v0, u0, v1, u1, v1};
  const GLint part = where_mask_is_clear ? GL_ONE_MINUS_SRC_ALPHA : GL_SRC_ALPHA;
  glVertexPointer(2, GL_FLOAT, 0, corners);
  glTexCoordPointer(2, GL_FLOAT, 0, within);
  glActiveTexture(GL_TEXTURE1);
  glClientActiveTexture(GL_TEXTURE1);
  glEnable(GL_TEXTURE_2D);
  glEnableClientState(GL_TEXTURE_COORD_ARRAY);
  glTexCoordPointer(2, GL_FLOAT, 0, within);
  glBindTexture(GL_TEXTURE_2D, mask->name);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
  glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_MODULATE);
  glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, GL_PREVIOUS);
  glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
  glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_RGB, GL_TEXTURE);
  glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, part);
  glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);
  glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, GL_PREVIOUS);
  glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);
  glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_ALPHA, GL_TEXTURE);
  glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA, part);
  glActiveTexture(GL_TEXTURE0);
  glClientActiveTexture(GL_TEXTURE0);

  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  set_colour(ambient, 1, 1);
  glBindTexture(GL_TEXTURE_2D, scene->colour.name);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  if (wet > 0.004) {
    set_colour(ambient, wet, wet);
    glBindTexture(GL_TEXTURE_2D, scene->rain.name);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  }
  if (white > 0.004) {
    set_colour(ambient, white, white);
    glBindTexture(GL_TEXTURE_2D, scene->snow.name);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  }
  const kaps_city_night night = kaps_city_night_pictures(lights, scene->have_snow_night ? white : 0);
  glBlendFunc(GL_ONE, GL_ONE);
  if (night.dry > 0.004) {
    glColor4f((GLfloat)night.dry, (GLfloat)night.dry, (GLfloat)night.dry, 1);
    glBindTexture(GL_TEXTURE_2D, scene->lights.name);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  }
  if (night.snowy > 0.004) {
    glColor4f((GLfloat)night.snowy, (GLfloat)night.snowy, (GLfloat)night.snowy, 1);
    glBindTexture(GL_TEXTURE_2D, scene->snow_night.name);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  }

  glActiveTexture(GL_TEXTURE1);
  glClientActiveTexture(GL_TEXTURE1);
  glDisableClientState(GL_TEXTURE_COORD_ARRAY);
  glDisable(GL_TEXTURE_2D);
  glActiveTexture(GL_TEXTURE0);
  glClientActiveTexture(GL_TEXTURE0);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}

/* The same drawing painted wet or under snow, brought in over the day picture by
 * `share`. These pictures have no cut-out of their own, so the second texture
 * unit lends them the day picture's. */
static void draw_plate(const city_texture *plate, const double ambient[3], double share) {
  const GLfloat w = scene->width, h = scene->height;
  const GLfloat corners[] = {0, 0, w, 0, 0, h, w, h};
  const GLfloat within[] = {0, 0, w / SHEET, 0, 0, h / SHEET, w / SHEET, h / SHEET};
  glVertexPointer(2, GL_FLOAT, 0, corners);
  glTexCoordPointer(2, GL_FLOAT, 0, within);
  glActiveTexture(GL_TEXTURE1);
  glClientActiveTexture(GL_TEXTURE1);
  glEnable(GL_TEXTURE_2D);
  glEnableClientState(GL_TEXTURE_COORD_ARRAY);
  glTexCoordPointer(2, GL_FLOAT, 0, within);
  glBindTexture(GL_TEXTURE_2D, scene->colour.name);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
  glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_REPLACE);
  glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, GL_PREVIOUS);
  glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
  glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);
  glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, GL_PREVIOUS);
  glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);
  glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_ALPHA, GL_TEXTURE);
  glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
  glActiveTexture(GL_TEXTURE0);
  glClientActiveTexture(GL_TEXTURE0);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  set_colour(ambient, share, share);
  glBindTexture(GL_TEXTURE_2D, plate->name);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glActiveTexture(GL_TEXTURE1);
  glClientActiveTexture(GL_TEXTURE1);
  glDisableClientState(GL_TEXTURE_COORD_ARRAY);
  glDisable(GL_TEXTURE_2D);
  glActiveTexture(GL_TEXTURE0);
  glClientActiveTexture(GL_TEXTURE0);
}

/* Shapes without a picture: a fan of flat or shaded colour. Colours carry their own alpha, unscaled. */
static void begin_shapes(void) {
  glDisable(GL_TEXTURE_2D);
  glDisableClientState(GL_TEXTURE_COORD_ARRAY);
  glEnableClientState(GL_COLOR_ARRAY);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

static void end_shapes(void) {
  glDisableClientState(GL_COLOR_ARRAY);
  glEnableClientState(GL_TEXTURE_COORD_ARRAY);
  glEnable(GL_TEXTURE_2D);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}

static void put_colour(GLubyte *out, double r, double g, double b, double a) {
  out[0] = (GLubyte)(fmin(1, fmax(0, r)) * 255);
  out[1] = (GLubyte)(fmin(1, fmax(0, g)) * 255);
  out[2] = (GLubyte)(fmin(1, fmax(0, b)) * 255);
  out[3] = (GLubyte)(fmin(1, fmax(0, a)) * 255);
}

/* Part of an ellipse as a fan: from `from` to `to` radians, its centre one colour and its rim another. */
static void draw_fan(double cx, double cy, double rx, double ry, double from, double to, const double centre[4], const double rim[4]) {
  enum { STEPS = 24 };
  GLfloat points[(STEPS + 2) * 2];
  GLubyte colours[(STEPS + 2) * 4];
  points[0] = (GLfloat)cx;
  points[1] = (GLfloat)cy;
  put_colour(colours, centre[0], centre[1], centre[2], centre[3]);
  for (int i = 0; i <= STEPS; i++) {
    double angle = from + (to - from) * i / STEPS;
    points[(i + 1) * 2] = (GLfloat)(cx + cos(angle) * rx);
    points[(i + 1) * 2 + 1] = (GLfloat)(cy + sin(angle) * ry);
    put_colour(colours + (i + 1) * 4, rim[0], rim[1], rim[2], rim[3]);
  }
  glVertexPointer(2, GL_FLOAT, 0, points);
  glColorPointer(4, GL_UNSIGNED_BYTE, 0, colours);
  glDrawArrays(GL_TRIANGLE_FAN, 0, STEPS + 2);
}

static void draw_sky(const double top[3], const double horizon[3]) {
  const GLfloat w = scene->width, h = scene->height;
  const GLfloat corners[] = {0, 0, w, 0, 0, h * 0.5f, w, h * 0.5f, 0, h, w, h};
  GLubyte colours[6 * 4];
  for (int i = 0; i < 6; i++) {
    const double *c = i < 2 ? top : horizon;
    put_colour(colours + i * 4, c[0], c[1], c[2], 1);
  }
  glDisable(GL_BLEND);
  glVertexPointer(2, GL_FLOAT, 0, corners);
  glColorPointer(4, GL_UNSIGNED_BYTE, 0, colours);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 6);
  glEnable(GL_BLEND);
}

/* Fog as four rows across the screen, thickest toward the skyline: the corners, where
 * each falls on a full-screen picture, and the fog's colour with its thickness. */
static void fog_rows(GLfloat points[16], GLfloat within[16], GLubyte colours[32], const double horizon[3], const double slate[3], double fog,
                     double strength) {
  static const GLfloat rows[] = {0, 0.45f, 0.75f, 1};
  static const double thick[] = {0.5, 0.82, 0.45, 0.2};
  for (int i = 0; i < 4; i++) {
    points[i * 4] = 0;
    points[i * 4 + 1] = points[i * 4 + 3] = rows[i] * scene->height;
    points[i * 4 + 2] = scene->width;
    for (int side = 0; side < 2; side++) {
      within[(i * 2 + side) * 2] = points[(i * 2 + side) * 2] / SHEET;
      within[(i * 2 + side) * 2 + 1] = points[(i * 2 + side) * 2 + 1] / SHEET;
      put_colour(colours + (i * 2 + side) * 4, horizon[0] * 0.55 + slate[0] * 0.65, horizon[1] * 0.55 + slate[1] * 0.65, horizon[2] * 0.55 + slate[2] * 0.65,
                 thick[i] * fog * strength);
    }
  }
}

/* A sprite centred on a point, `size` across, under a colour. Colours here are already multiplied by their strength. */
static void draw_sky_sprite(city_rect on_sheet, double x, double y, double size, double r, double g, double b, double strength) {
  const city_rect at = {(GLfloat)(x - size / 2), (GLfloat)(y - size / 2), (GLfloat)size, (GLfloat)size};
  glColor4f((GLfloat)(r * strength), (GLfloat)(g * strength), (GLfloat)(b * strength), (GLfloat)strength);
  draw_sprite(&scene->sky, on_sheet, at);
}

/* A painted sun: a flat warm disc with a soft ink edge and a faint halo, never a glare. Low in
 * the sky it turns amber and lights the air around it, from behind the buildings. */
static void draw_sun(kaps_city_place at, double seen) {
  const double low = fmin(1, fmax(0, 1 - at.height / 18));
  if (low > 0) draw_sky_sprite(scene->glow, at.x, at.y, SUN_RADIUS * 14, 1, 0.80 - 0.10 * low, 0.56 - 0.14 * low, 0.42 * low * seen);
  /* The disc fills six tenths of its picture; the rest is its halo. */
  draw_sky_sprite(scene->sun, at.x, at.y, SUN_RADIUS * 2 / 0.6, 1, 1 - 0.20 * low, 1 - 0.42 * low, seen);
}

/* The sun behind an overcast sky: a pale brightening with no disc. */
static void draw_sun_glow(kaps_city_place at, double strength) {
  draw_sky_sprite(scene->glow, at.x, at.y, SUN_RADIUS * 14, 1, 0.98, 0.93, strength);
}

/* The moon: the owner's photograph of the phase nearest tonight's. Its dark part is see-through, so the sky shows there. */
static void draw_moon(kaps_city_place at, double phase, double seen) {
  const int which = kaps_city_moon_picture(phase, scene->moon_count);
  if (which < 0) return;
  draw_sky_sprite(scene->moons[which], at.x, at.y, MOON_RADIUS * 2, 1, 1, 1, seen);
}

/* The train is a solid: its front face pushed back toward the vanishing point. Each of its lines
 * to the vanishing point is cut into steps of equal depth; every point keeps its own depth as the
 * train moves, so it keeps its shape. Corners go to OpenGL with their depth, which clips what is
 * past the eye and keeps the skin from bending between corners. */
static void draw_train(double along) {
  enum { STEPS = 14 };
  GLfloat points[(STEPS + 2) * 2 * 4], within[(STEPS + 2) * 2 * 2];
  const city_rect at = scene->train.at, on = scene->train.on_sheet;
  glBindTexture(GL_TEXTURE_2D, scene->movers.name);
  glVertexPointer(4, GL_FLOAT, 0, points);
  glTexCoordPointer(2, GL_FLOAT, 0, within);
  for (int i = 0; i + 1 < scene->train_line_count; i++) {
    int count = 0;
    for (int j = 0; j <= STEPS + 1; j++) {
      const double zeta = j <= STEPS ? scene->train_far + (1 - scene->train_far) * j / STEPS : 1;
      for (int side = 0; side < 2; side++) {
        const GLfloat *line = scene->train_lines[i + side];
        const double fx = j <= STEPS ? line[0] : line[2], fy = j <= STEPS ? line[1] : line[3]; /* the last step crosses the front face itself */
        const kaps_city_solid_point rest = kaps_city_solid(fx, fy, zeta, 0, scene->vanish_x, scene->vanish_y);
        const kaps_city_solid_point now = kaps_city_solid(fx, fy, zeta, along, scene->vanish_x, scene->vanish_y);
        points[count * 4] = (GLfloat)now.x;
        points[count * 4 + 1] = (GLfloat)now.y;
        points[count * 4 + 2] = 0;
        points[count * 4 + 3] = (GLfloat)now.w;
        within[count * 2] = (GLfloat)((on.x + (rest.x / rest.w - at.x) / at.w * on.w) / SHEET);
        within[count * 2 + 1] = (GLfloat)((on.y + (rest.y / rest.w - at.y) / at.h * on.h) / SHEET);
        count++;
      }
    }
    glDrawArrays(GL_TRIANGLE_STRIP, 0, count);
  }
}

/* --- the clock and the billboards: drawn with Core Graphics into textures --------- */

/* Big, bold, tall digits of milky glass, for a clock that stands in the sky behind the buildings. */
static void make_clock(int hour, int minute, BOOL twenty_four) {
  uint8_t *pixels;
  CGContextRef c = make_bitmap(&pixels);
  if (c == NULL) return;
  char text[8];
  int shown = twenty_four ? hour : (hour % 12 == 0 ? 12 : hour % 12);
  snprintf(text, sizeof text, twenty_four ? "%02d:%02d" : "%d:%02d", shown, minute);
  const CGFloat size = scene->clock_size, tall = scene->clock_tall, margin = 12;
  /* Measure it first, then draw it right-aligned in a box at the top of the bitmap. */
  CGContextSelectFont(c, "HelveticaNeue-Bold", size, kCGEncodingMacRoman);
  CGContextSetCharacterSpacing(c, -2.5f);
  CGContextSetTextDrawingMode(c, kCGTextInvisible);
  CGContextShowTextAtPoint(c, 0, 0, text, strlen(text));
  const CGFloat wide = CGContextGetTextPosition(c).x;
  const CGFloat high = size * 0.74f * tall;
  scene->clock_w = wide + margin * 2;
  scene->clock_h = high + margin * 2;
  /* The bitmap's first row is its top: text space is flipped, so move the origin to the box's baseline. */
  CGContextTranslateCTM(c, margin, SHEET - margin - high);
  CGContextScaleCTM(c, 1, tall);
  /* A soft shadow lifts the glass off the sky. */
  CGContextSaveGState(c);
  CGContextSetShadowWithColor(c, CGSizeMake(0, -3), 8, [UIColor colorWithRed:0.06f green:0.08f blue:0.16f alpha:0.55f].CGColor);
  CGContextSetRGBFillColor(c, 0.08f, 0.09f, 0.16f, 0.22f);
  CGContextSetTextDrawingMode(c, kCGTextFill);
  CGContextShowTextAtPoint(c, 0, 0, text, strlen(text));
  CGContextRestoreGState(c);
  /* The body: milky, brighter at the top and the foot, as thick glass catches light. */
  CGContextSaveGState(c);
  CGContextSetTextDrawingMode(c, kCGTextClip);
  CGContextShowTextAtPoint(c, 0, 0, text, strlen(text));
  CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
  const CGFloat milk[] = {1, 1, 1, 0.72f, 1, 1, 1, 0.54f, 1, 1, 1, 0.88f};
  const CGFloat stops[] = {0, 0.5f, 1};
  CGGradientRef gradient = CGGradientCreateWithColorComponents(space, milk, stops, 3);
  CGContextDrawLinearGradient(c, gradient, CGPointMake(0, 0), CGPointMake(0, high / tall), 0);
  CGGradientRelease(gradient);
  CGColorSpaceRelease(space);
  CGContextRestoreGState(c);
  /* The rim: a darker edge below and right, a bright one above and left. */
  CGContextSetTextDrawingMode(c, kCGTextStroke);
  CGContextSetLineJoin(c, kCGLineJoinRound);
  CGContextSetLineWidth(c, 1.2f);
  CGContextSetRGBStrokeColor(c, 0.12f, 0.14f, 0.26f, 0.40f);
  CGContextShowTextAtPoint(c, 0.6f, -0.6f, text, strlen(text));
  CGContextSetLineWidth(c, 0.9f);
  CGContextSetRGBStrokeColor(c, 1, 1, 1, 0.88f);
  CGContextShowTextAtPoint(c, -0.3f, 0.4f, text, strlen(text));
  CGContextRelease(c);
  make_texture(pixels, (size_t)scene->clock_w, (size_t)scene->clock_h, AS_CUTOUT, YES, &scene->clock);
  free(pixels);
}

/* A billboard's face: a number on a lit panel, drawn at twice the size it shows at. */
static void make_board(int index, const char *text, const double colour[3]) {
  uint8_t *pixels;
  CGContextRef c = make_bitmap(&pixels);
  if (c == NULL) return;
  const CGFloat w = 64, h = 40;
  const BOOL unread = scene->boards[index].shows == KAPS_CITY_SHOWS_UNREAD;
  CGContextTranslateCTM(c, 0, SHEET - h);
  if (unread) {
    CGContextSetRGBFillColor(c, 0.11f, 0.16f, 0.27f, 1);
    CGContextFillRect(c, CGRectMake(0, 0, w, h));
    CGContextSetRGBFillColor(c, 0.90f, 0.28f, 0.30f, 1);
    CGContextFillEllipseInRect(c, CGRectMake(w / 2 - 17, h / 2 - 17, 34, 34));
  } else {
    CGContextSetRGBFillColor(c, (CGFloat)colour[0], (CGFloat)colour[1], (CGFloat)colour[2], 1);
    CGContextFillRect(c, CGRectMake(0, 0, w, h));
    CGContextSetRGBFillColor(c, 1, 1, 1, 0.14f); /* a lighter top half, as a lit screen has */
    CGContextFillRect(c, CGRectMake(0, h / 2, w, h / 2));
  }
  /* The degree sign is not in the simple encoding the old text calls use: it is drawn as a ring. */
  char digits[8];
  size_t length = strcspn(text, "\xC2");
  snprintf(digits, sizeof digits, "%.*s", (int)length, text);
  const BOOL degrees = text[length] != '\0';
  CGContextSelectFont(c, "HelveticaNeue-Bold", strlen(digits) > 2 ? 26 : 31, kCGEncodingMacRoman);
  CGContextSetTextDrawingMode(c, kCGTextInvisible);
  CGContextShowTextAtPoint(c, 0, 0, digits, strlen(digits));
  const CGFloat wide = CGContextGetTextPosition(c).x + (degrees ? 9 : 0);
  CGContextSetTextDrawingMode(c, kCGTextFill);
  CGContextSetRGBFillColor(c, 1, 1, 1, 1);
  CGContextShowTextAtPoint(c, (w - wide) / 2, 9, digits, strlen(digits));
  if (degrees) {
    CGContextSetRGBStrokeColor(c, 1, 1, 1, 1);
    CGContextSetLineWidth(c, 2.4f);
    CGContextStrokeEllipseInRect(c, CGRectMake((w + wide) / 2 - 7, 23, 6, 6));
  }
  CGContextRelease(c);
  make_texture(pixels, (size_t)w, (size_t)h, AS_CUTOUT, YES, &scene->boards[index].face);
  free(pixels);
}

static void round_rect(CGContextRef c, CGFloat x, CGFloat y, CGFloat w, CGFloat h, CGFloat r) {
  CGContextBeginPath(c);
  CGContextMoveToPoint(c, x + r, y);
  CGContextAddArcToPoint(c, x + w, y, x + w, y + h, r);
  CGContextAddArcToPoint(c, x + w, y + h, x, y + h, r);
  CGContextAddArcToPoint(c, x, y + h, x, y, r);
  CGContextAddArcToPoint(c, x, y, x + w, y, r);
  CGContextClosePath(c);
}

static void icon_cloud(CGContextRef c, CGFloat x, CGFloat y) {
  CGContextBeginPath(c);
  CGContextMoveToPoint(c, x - 6, y + 4);
  CGContextAddArc(c, x - 5, y + 1, 3, 1.6f, 4.6f, 0);
  CGContextAddArc(c, x - 1, y - 2, 4, 3.6f, 5.9f, 0);
  CGContextAddArc(c, x + 4, y + 1, 3, 4.9f, 1.5f + 6.2832f, 0);
  CGContextClosePath(c);
  CGContextStrokePath(c);
}

static void icon_sun(CGContextRef c, CGFloat x, CGFloat y, CGFloat r) {
  CGContextStrokeEllipseInRect(c, CGRectMake(x - r, y - r, r * 2, r * 2));
  for (int ray = 0; ray < 8; ray++) {
    const CGFloat a = ray * 0.7854f;
    CGContextMoveToPoint(c, x + cosf(a) * (r + 2), y + sinf(a) * (r + 2));
    CGContextAddLineToPoint(c, x + cosf(a) * (r + 4), y + sinf(a) * (r + 4));
  }
  CGContextStrokePath(c);
}

static void icon(CGContextRef c, kaps_city_weather_kind kind, CGFloat x, CGFloat y) {
  switch (kind) {
    case KAPS_CITY_CLEAR: icon_sun(c, x, y, 3.6f); break;
    case KAPS_CITY_PARTLY:
      icon_sun(c, x + 3, y - 3, 2.6f);
      icon_cloud(c, x, y + 1);
      break;
    case KAPS_CITY_CLOUDY: icon_cloud(c, x, y - 1); break;
    case KAPS_CITY_FOG:
      for (int row = -1; row <= 1; row++) {
        CGContextMoveToPoint(c, x - 7, y + row * 4);
        CGContextAddCurveToPoint(c, x - 3, y + row * 4 - 2.5f, x + 3, y + row * 4 + 2.5f, x + 7, y + row * 4);
      }
      CGContextStrokePath(c);
      break;
    case KAPS_CITY_RAIN:
      icon_cloud(c, x, y - 3);
      for (int drop = -1; drop <= 1; drop++) {
        CGContextMoveToPoint(c, x + drop * 4, y + 4);
        CGContextAddLineToPoint(c, x + drop * 4 - 1, y + 7);
      }
      CGContextStrokePath(c);
      break;
    case KAPS_CITY_STORM:
      icon_cloud(c, x, y - 3);
      CGContextMoveToPoint(c, x + 1, y + 3);
      CGContextAddLineToPoint(c, x - 2, y + 6.5f);
      CGContextAddLineToPoint(c, x + 1, y + 6.5f);
      CGContextAddLineToPoint(c, x - 1, y + 10);
      CGContextStrokePath(c);
      break;
    default: /* snow */
      icon_cloud(c, x, y - 3);
      for (int flake = -1; flake <= 1; flake++) CGContextFillEllipseInRect(c, CGRectMake(x + flake * 4 - 0.9f, y + 5.1f, 1.8f, 1.8f));
      break;
  }
}

/* The card's outline: a round-cornered box `w` by `h` with the tab as a bump in the middle of its top edge. */
static void card_outline(CGContextRef c, CGFloat w, CGFloat h, CGFloat tab_w, CGFloat tab_h, CGFloat inset) {
  const CGFloat x = inset, y = tab_h + inset, right = w - inset, bottom = tab_h + h - inset, r = 16 - inset;
  const CGFloat from = (w - tab_w) / 2 + inset, to = (w + tab_w) / 2 - inset, top = inset, fillet = 6, round = 11;
  CGContextBeginPath(c);
  CGContextMoveToPoint(c, x + r, y);
  CGContextAddLineToPoint(c, from - fillet, y);
  CGContextAddArcToPoint(c, from, y, from, y - fillet, fillet);
  CGContextAddArcToPoint(c, from, top, from + round, top, round);
  CGContextAddArcToPoint(c, to, top, to, top + round, round);
  CGContextAddLineToPoint(c, to, y - fillet);
  CGContextAddArcToPoint(c, to, y, to + fillet, y, fillet);
  CGContextAddArcToPoint(c, right, y, right, y + r, r);
  CGContextAddArcToPoint(c, right, bottom, right - r, bottom, r);
  CGContextAddArcToPoint(c, x, bottom, x, bottom - r, r);
  CGContextAddArcToPoint(c, x, y, x + r, y, r);
  CGContextClosePath(c);
}

/* `text` with its middle at `x`, `y`. */
static void draw_centred(const char *text, UIFont *font, CGFloat x, CGFloat y) {
  NSString *words = [NSString stringWithUTF8String:text];
  if ([words length] == 0) return;
  const CGSize size = [words sizeWithFont:font];
  [words drawAtPoint:CGPointMake(roundf(x - size.width / 2), roundf(y - font.lineHeight / 2)) withFont:font];
}

/* The card's picture: smoked glass, dark enough that white text reads over a sunlit street, with a
 * gloss across its top and a bright rim. The tab on its top edge holds the city's name; under it are a
 * hairline and the week, with a brighter pill down the column of the day shown. Each frame the picture
 * is drawn as far up from under the screen as the card has slid, and the ticker over it. */
static void make_strip(const kaps_city_weather_kind kinds[STRIP_DAYS], const kaps_day_text said[STRIP_DAYS], int days, int shown, NSString *city) {
  uint8_t *pixels;
  CGContextRef c = make_bitmap(&pixels);
  if (c == NULL) return;
  /* The tab is cut to the city's name. A very long name is cut short with dots. */
  UIFont *font = [UIFont boldSystemFontOfSize:NAME_SIZE];
  scene->name_w = [city length] > 0 ? ceilf([city sizeWithFont:font].width) : 0;
  scene->card = kaps_city_card_of(scene->width, scene->height, scene->pet_right, scene->name_w, 1);
  const kaps_city_card *card = &scene->card;
  const CGFloat w = (CGFloat)card->w, h = (CGFloat)card->h, pad = (CGFloat)card->pad, tab_w = (CGFloat)card->tab_w, tab_h = (CGFloat)card->tab_h;
  /* Drawn as UIKit draws: rows counted down from the top. */
  CGContextTranslateCTM(c, 0, SHEET);
  CGContextScaleCTM(c, 1, -1);
  UIGraphicsPushContext(c);
  /* The glass. */
  card_outline(c, w, h, tab_w, tab_h, 0);
  CGContextSetRGBFillColor(c, 0.05f, 0.07f, 0.14f, 0.62f);
  CGContextFillPath(c);
  CGContextSaveGState(c);
  card_outline(c, w, h, tab_w, tab_h, 0);
  CGContextClip(c);
  CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
  const CGFloat gloss[] = {1, 1, 1, 0.18f, 1, 1, 1, 0.04f, 1, 1, 1, 0.0f};
  const CGFloat stops[] = {0, 0.9f, 1};
  CGGradientRef shine = CGGradientCreateWithColorComponents(space, gloss, stops, 3);
  CGContextDrawLinearGradient(c, shine, CGPointMake(0, 0), CGPointMake(0, tab_h + 20), 0);
  CGGradientRelease(shine);
  CGColorSpaceRelease(space);
  CGContextRestoreGState(c);
  card_outline(c, w, h, tab_w, tab_h, 0.5f);
  CGContextSetRGBStrokeColor(c, 1, 1, 1, 0.60f);
  CGContextSetLineWidth(c, 0.8f);
  CGContextStrokePath(c);
  /* The handle: the city's name on the tab. */
  if ([city length] > 0) {
    CGContextSaveGState(c);
    CGContextSetShadowWithColor(c, CGSizeMake(0, 1), 2, [UIColor colorWithWhite:0 alpha:0.6f].CGColor);
    [[UIColor colorWithWhite:1 alpha:0.98f] set];
    const CGRect row = CGRectMake((w - tab_w) / 2 + 12, roundf((tab_h - font.lineHeight) / 2 + 1), tab_w - 24, font.lineHeight);
    [city drawInRect:row withFont:font lineBreakMode:UILineBreakModeTailTruncation alignment:UITextAlignmentCenter];
    CGContextRestoreGState(c);
  }

  /* What the card holds, in rows counted from the card's top. */
  CGContextTranslateCTM(c, 0, tab_h - (CGFloat)card->y);
  /* The hairline over the week. */
  CGContextSetRGBFillColor(c, 1, 1, 1, 0.18f);
  CGContextFillRect(c, CGRectMake(pad, floorf((CGFloat)card->rule_y), w - 2 * pad, 1));
  /* The pill down the column of the day being shown. */
  const CGFloat week = (CGFloat)card->week_y, week_h = (CGFloat)card->week_h;
  round_rect(c, slot_x(shown) - 19, week, 38, week_h, 10);
  CGContextSetRGBFillColor(c, 1, 1, 1, 0.20f);
  CGContextFillPath(c);
  round_rect(c, slot_x(shown) - 18.5f, week + 0.5f, 37, week_h - 1, 9.5f);
  CGContextSetRGBStrokeColor(c, 1, 1, 1, 0.70f);
  CGContextSetLineWidth(c, 0.8f);
  CGContextStrokePath(c);
  /* Each day: its name, icon, high and low. */
  CGContextSetLineCap(c, kCGLineCapRound);
  CGContextSetLineJoin(c, kCGLineJoinRound);
  CGContextSetShadowWithColor(c, CGSizeMake(0, 1), 1.5f, [UIColor colorWithWhite:0 alpha:0.55f].CGColor);
  UIFont *small = [UIFont systemFontOfSize:10], *bold = [UIFont boldSystemFontOfSize:11], *plain = [UIFont systemFontOfSize:11];
  for (int day = 0; day < days; day++) {
    const CGFloat x = slot_x(day);
    [[UIColor colorWithWhite:1 alpha:0.8f] set];
    draw_centred(said[day].name, small, x, (CGFloat)card->names_y);
    CGContextSetRGBStrokeColor(c, 1, 1, 1, 1);
    CGContextSetRGBFillColor(c, 1, 1, 1, 1);
    CGContextSetLineWidth(c, 1.5f);
    icon(c, kinds[day], x, (CGFloat)card->icons_y);
    [[UIColor colorWithWhite:1 alpha:0.98f] set];
    draw_centred(said[day].high, bold, x, (CGFloat)card->highs_y);
    [[UIColor colorWithWhite:1 alpha:0.66f] set];
    draw_centred(said[day].low, plain, x, (CGFloat)card->lows_y);
  }
  UIGraphicsPopContext();
  CGContextRelease(c);
  make_texture(pixels, (size_t)ceilf(w), (size_t)ceilf(tab_h + h), AS_CUTOUT, NO, &scene->strip);
  free(pixels);
}

/* The conditions line as a picture: one row of white text with a soft shadow, as wide as the text. */
static void make_ticker(NSString *line) {
  uint8_t *pixels;
  CGContextRef c = make_bitmap(&pixels);
  if (c == NULL) return;
  UIFont *font = [UIFont systemFontOfSize:12];
  const CGSize size = [line sizeWithFont:font];
  scene->ticker_w = fminf(SHEET, ceilf(size.width) + 4);
  scene->ticker_h = ceilf(size.height) + 3;
  CGContextTranslateCTM(c, 0, SHEET);
  CGContextScaleCTM(c, 1, -1);
  UIGraphicsPushContext(c);
  CGContextSetShadowWithColor(c, CGSizeMake(0, 1), 2.5f, [UIColor colorWithWhite:0 alpha:0.75f].CGColor);
  [[UIColor colorWithWhite:1 alpha:0.97f] set];
  [line drawAtPoint:CGPointMake(2, 0) withFont:font];
  UIGraphicsPopContext();
  CGContextRelease(c);
  if (scene->ticker.name != 0) glDeleteTextures(1, &scene->ticker.name);
  make_texture(pixels, (size_t)scene->ticker_w, (size_t)scene->ticker_h, AS_CUTOUT, NO, &scene->ticker);
  free(pixels);
}

/* The ticker's picture with its left edge at `x`, showing only what falls between `from` and `to`. */
static void draw_ticker_at(GLfloat x, GLfloat y, GLfloat from, GLfloat to) {
  const GLfloat left = fmaxf(x, from), right = fminf(x + scene->ticker_w, to);
  if (right <= left) return;
  const city_rect on = {left - x, 0, right - left, scene->ticker_h};
  const city_rect at = {left, y, right - left, scene->ticker_h};
  draw_sprite(&scene->ticker, on, at);
}

@interface KapsCityWallpaperView ()
- (void)frame:(CADisplayLink *)sender;
- (void)draw;
- (void)readSettings;
- (void)turned;
- (void)measureSpeed;
- (void)slideWeek:(BOOL)opening at:(CFAbsoluteTime)wall;
@end

@implementation KapsCityWallpaperView

+ (Class)layerClass {
  return [CAEAGLLayer class];
}

- (id)initWithFrame:(CGRect)frame weather:(KapsWeatherService *)aWeather {
  if ((self = [super initWithFrame:frame])) {
    weather = [aWeather retain];
    shownMinute = -1;
    CAEAGLLayer *layer = (CAEAGLLayer *)self.layer;
    layer.opaque = YES;
    layer.drawableProperties = [NSDictionary dictionaryWithObjectsAndKeys:[NSNumber numberWithBool:NO], kEAGLDrawablePropertyRetainedBacking,
                                                                           kEAGLColorFormatRGB565, kEAGLDrawablePropertyColorFormat, nil];
    context = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES1];
    forget_scenes();
    if (context == nil || ![EAGLContext setCurrentContext:context] || !load_scene()) {
      [self release];
      return nil;
    }
    tappedDay = -1;
    [self readSettings];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(readSettings) name:KapsWallpaperSettingsDidChangeNotification object:nil];
    [[UIDevice currentDevice] beginGeneratingDeviceOrientationNotifications];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(turned) name:UIDeviceOrientationDidChangeNotification object:nil];
    [self turned]; /* chosen again while the iPod is on its side: no turn is coming to say so */
  }
  return self;
}

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [link invalidate];
  if ([EAGLContext currentContext] == context) [EAGLContext setCurrentContext:nil];
  [context release];
  [weather release];
  [super dealloc];
}

/* The wallpaper's own settings: which pet, and whether the billboards are lit. */
- (void)readSettings {
  [EAGLContext setCurrentContext:context];
  load_pet([[KapsWallpapers choiceFor:@"pet" ofWallpaper:@"city"] UTF8String]);
  billboards = [[KapsWallpapers choiceFor:@"billboards" ofWallpaper:@"city"] isEqualToString:@"on"];
}

/* The iPod was turned: show the view drawn for that way up. Lying flat keeps the last one. */
- (void)turned {
  int now = turn;
  switch ([UIDevice currentDevice].orientation) {
    case UIDeviceOrientationPortrait: now = 0; break;
    case UIDeviceOrientationLandscapeLeft: now = 1; break;   /* Home button on the right */
    case UIDeviceOrientationLandscapeRight: now = -1; break; /* Home button on the left */
    default: break;
  }
#ifdef KAPS_DEV
  { /* `kaps-notify dev.kaps.city.turn 1` (or 2 for the other way, 0 for upright) stands in for turning the iPod */
    static int token = -1;
    uint64_t asked = 0;
    if (token == -1) notify_register_check("dev.kaps.city.turn", &token);
    if (token != -1 && notify_get_state(token, &asked) == NOTIFY_STATUS_OK && asked > 0) now = asked == 3 ? 0 : (asked == 2 ? -1 : 1);
  }
#endif
  if (now == turn && scene->loaded) return;
  [EAGLContext setCurrentContext:context];
  city_scene *before = scene;
  scene = &scenes[now == 0 ? 0 : 1];
  if (!load_scene()) { /* that view's pictures are missing: stay as we were */
    scene = before;
    return;
  }
  turn = now;
  shownMinute = -1;
  stripState = 0;
  tickerState = 0;
  scene->pet_name[0] = '\0';
  [self readSettings];
}

/* The card sets off toward open or shut from wherever it is now. Shut, the scene goes back to today. */
- (void)slideWeek:(BOOL)opening at:(CFAbsoluteTime)wall {
  drawerFrom = kaps_city_drawer(drawerFrom, drawerOpening, wall - drawerAt);
  drawerOpening = opening;
  drawerAt = wall;
  cardTouchedAt = wall;
  if (!opening) tappedDay = -1;
}

/* A tap on the card's tab, the city's name at the bottom of the screen, slides the card up or back
 * down; a tap on a day of the open card shows that day's forecast for 30 seconds. */
- (void)touchesEnded:(NSSet *)touches withEvent:(UIEvent *)event {
  CGPoint at = [[touches anyObject] locationInView:self];
  /* In landscape the scene is drawn turned, so the touch is turned back. */
  if (turn == 1) at = CGPointMake(at.y, self.bounds.size.width - at.x);
  if (turn == -1) at = CGPointMake(self.bounds.size.height - at.y, at.x);
  const CFAbsoluteTime wall = CFAbsoluteTimeGetCurrent();
  const kaps_city_card card =
      kaps_city_card_of(scene->width, scene->height, scene->pet_right, scene->name_w, kaps_city_drawer(drawerFrom, drawerOpening, wall - drawerAt));
  const int day = kaps_city_card_day_at(&card, at.x, at.y, STRIP_DAYS);
  if (day >= 0) {
    tappedDay = day;
    tappedAt = cardTouchedAt = wall;
  } else if (kaps_city_card_tab_at(&card, at.x, at.y)) {
    [self slideWeek:!drawerOpening at:wall];
  } else {
    [super touchesEnded:touches withEvent:event];
  }
}

/* The drawing surface is made once the view has its size. */
- (void)layoutSubviews {
  [super layoutSubviews];
  [EAGLContext setCurrentContext:context];
  if (framebuffer != 0) {
    glDeleteFramebuffersOES(1, &framebuffer);
    glDeleteRenderbuffersOES(1, &colorbuffer);
  }
  glGenFramebuffersOES(1, &framebuffer);
  glGenRenderbuffersOES(1, &colorbuffer);
  glBindFramebufferOES(GL_FRAMEBUFFER_OES, framebuffer);
  glBindRenderbufferOES(GL_RENDERBUFFER_OES, colorbuffer);
  [context renderbufferStorage:GL_RENDERBUFFER_OES fromDrawable:(CAEAGLLayer *)self.layer];
  glFramebufferRenderbufferOES(GL_FRAMEBUFFER_OES, GL_COLOR_ATTACHMENT0_OES, GL_RENDERBUFFER_OES, colorbuffer);
  glGetRenderbufferParameterivOES(GL_RENDERBUFFER_OES, GL_RENDERBUFFER_WIDTH_OES, &backingWidth);
  glGetRenderbufferParameterivOES(GL_RENDERBUFFER_OES, GL_RENDERBUFFER_HEIGHT_OES, &backingHeight);
  [self draw];
}

/* Draws while Kaps is in front and unlocked, 30 times a second. */
- (void)setRunning:(BOOL)value {
  running = value;
  [link invalidate];
  link = nil;
  if (!running) return;
  lastFrame = 0;
  link = [CADisplayLink displayLinkWithTarget:self selector:@selector(frame:)];
  link.frameInterval = 2;
  [link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
#ifdef KAPS_DEV
  if (!measured) [self performSelector:@selector(measureSpeed) withObject:nil afterDelay:5];
#endif
}

- (void)frame:(CADisplayLink *)sender {
#ifdef KAPS_DEV
  [self turned]; /* so the stand-in for turning the iPod is noticed */
#endif
  [self draw];
}

/* The city's own clock and today's sun and moon, in minutes after its midnight.
 * Without a forecast, the iPod's clock and an ordinary day stand in. */
- (const kaps_om_day *)minutes:(double *)minutes rises:(double[4])rises {
  long now = (long)time(NULL);
  const kaps_forecast *forecast = weather.forecast;
  const kaps_om_day *today = NULL;
  rises[0] = 6 * 60 + 10;
  rises[1] = 19 * 60 + 40;
  rises[2] = 20 * 60 + 30;
  rises[3] = 5 * 60 + 20;
  if (forecast == NULL || forecast->day_count == 0) {
    time_t stamp = now;
    struct tm local;
    localtime_r(&stamp, &local);
    *minutes = local.tm_hour * 60 + local.tm_min + local.tm_sec / 60.0;
  } else {
    long offset = forecast->utc_offset;
    *minutes = fmod((double)(now + offset), 86400) / 60;
    today = &forecast->days[0];
    for (size_t i = 0; i < forecast->day_count; i++) {
      if (forecast->days[i].time <= now) today = &forecast->days[i];
    }
    const long times[4] = {today->sunrise, today->sunset, today->moonrise, today->moonset};
    for (int i = 0; i < 4; i++) {
      if (times[i] != KAPS_OM_NO_TIME) rises[i] = fmod((double)(times[i] + offset), 86400) / 60;
    }
  }
#ifdef KAPS_DEV
  if (dev_moment() != 0) *minutes = (double)(dev_moment() % 10000);
#endif
  return today;
}

- (void)draw {
  if (framebuffer == 0 || !scene->loaded) return;
  [EAGLContext setCurrentContext:context];
  const CFAbsoluteTime wall = CFAbsoluteTimeGetCurrent();
  const double passed = lastFrame == 0 ? 0 : fmin(0.5, wall - lastFrame);
  lastFrame = wall;

  /* The moment: the city's time, its sun and moon, and its weather. */
  double minutes, rises[4];
  const kaps_om_day *today = [self minutes:&minutes rises:rises];
  const kaps_forecast *forecast = weather.forecast;
  kaps_city_weather_kind kind = KAPS_CITY_CLEAR;
  if (forecast != NULL && forecast->current.weather_code != KAPS_OM_NO_CODE) kind = kaps_city_weather_kind_of(forecast->current.weather_code);
#ifdef KAPS_DEV
  if (dev_moment() % 1000000 >= 10000) kind = (kaps_city_weather_kind)((dev_moment() % 1000000 / 10000 - 1) % KAPS_CITY_WEATHER_KINDS);
  /* The millions place stands in for touches on the card: 1 to 7 open the week and tap that day,
   * 8 only opens the week, 9 shuts it, and 0 goes back to today. */
  if ((int)(dev_moment() / 1000000) != devTap) {
    devTap = (int)(dev_moment() / 1000000);
    if (devTap == 9 && drawerOpening) [self slideWeek:NO at:wall];
    if (devTap >= 1 && devTap <= 8 && !drawerOpening) [self slideWeek:YES at:wall];
    tappedDay = devTap >= 1 && devTap <= 7 ? devTap - 1 : -1;
    tappedAt = cardTouchedAt = wall;
  }
#endif
  /* An open week shuts by itself 30 seconds after the last touch on the card. */
  if (wall < cardTouchedAt) cardTouchedAt = wall; /* the clock was set back */
  if (drawerOpening && kaps_city_drawer_timed_out(wall - cardTouchedAt)) [self slideWeek:NO at:wall];
  /* The week on the card: today as it is now, then each day's forecast. A tapped day shows for 30 seconds. */
  kaps_city_weather_kind week[STRIP_DAYS];
  kaps_day_text said[STRIP_DAYS];
  int days = 1;
  week[0] = kind;
  strcpy(said[0].name, "");
  strcpy(said[0].high, "--");
  strcpy(said[0].low, "--");
  if (forecast != NULL && today != NULL) {
    kaps_day_text_of(today, forecast->utc_offset, weather.units, &said[0]);
    for (const kaps_om_day *day = today + 1; day < forecast->days + forecast->day_count && days < STRIP_DAYS; day++) {
      kaps_day_text_of(day, forecast->utc_offset, weather.units, &said[days]);
      week[days++] = day->weather_code == KAPS_OM_NO_CODE ? KAPS_CITY_CLOUDY : kaps_city_weather_kind_of(day->weather_code);
    }
  }
  int shown = kaps_city_shown_day(tappedDay, wall - tappedAt);
  if (shown >= days) shown = 0;
  kind = week[shown];
  const kaps_city_weather *sky_now = kaps_city_weather_of(kind);
  const kaps_city_frame frame = {scene->width, scene->height, scene->skyline, 34};
  const double sun = kaps_city_height(minutes, rises[0], rises[1]);
  kaps_city_light light;
  kaps_city_light_at(sun, &scene->times, &light);

  /* Cloud dulls the sky toward slate blue and takes light off the city; lightning flashes now and then. */
  const double beat = fmod(wall, 9) / 9;
  const double flash = sky_now->flash ? fmax(0, 1 - beat * 22) + fmax(0, 1 - fabs(beat - 0.07) * 40) * 0.7 : 0;
  const double cover = sky_now->cloud, dull = cover * cover;
  const double bright = fmax(fmax(fmax(light.ambient[0], light.ambient[1]), light.ambient[2]), fmax(light.lights * 0.3, 0.12)) * (1 - sky_now->dim);
  /* Rain cloud is heavy: it darkens the cloud shapes and the sky behind them. */
  const double gloom = kaps_city_gloom(sky_now);
  const double slate[3] = {0.44 * bright * (1 - 0.4 * gloom), 0.52 * bright * (1 - 0.4 * gloom), 0.68 * bright * (1 - 0.3 * gloom)};
  double top[3], horizon[3], ambient[3], tint[3];
  for (int i = 0; i < 3; i++) {
    top[i] = light.sky_top[i] + (slate[i] * 0.85 - light.sky_top[i]) * dull * 0.9 + flash * 0.35;
    horizon[i] = light.sky_horizon[i] + (slate[i] * 1.15 - light.sky_horizon[i]) * dull * 0.9 + flash * 0.35;
    ambient[i] = light.ambient[i] * (1 - sky_now->dim) * (i == 0 ? 1 - 0.05 * sky_now->wet : 1) + flash * 0.25;
  }
  /* An overcast day is a closed grey sky, not a blue one with clouds in it. */
  kaps_city_overcast grey;
  kaps_city_overcast_of(sun, ambient, sky_now, &grey);
  for (int i = 0; i < 3; i++) {
    top[i] += (grey.top[i] - top[i]) * grey.share;
    horizon[i] += (grey.horizon[i] - horizon[i]) * grey.share;
  }
  wetness = kaps_city_approach(wetness, sky_now->wet > 0 && scene->have_rain ? 1 : 0, passed, 0.125);
  whiteness = kaps_city_approach(whiteness, sky_now->snow > 0 && scene->have_snow ? 1 : 0, passed, 0.125);
  static const double soaked[3] = {0.34, 0.26, 0.14};
  for (int i = 0; i < 3; i++) tint[i] = fmin(1, ambient[i] + light.lights * 0.5) * (1 - wetness * soaked[i]);

  glBindFramebufferOES(GL_FRAMEBUFFER_OES, framebuffer);
  glViewport(0, 0, backingWidth, backingHeight);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  const GLfloat across = turn == 0 ? scene->width : scene->height, down = turn == 0 ? scene->height : scene->width;
  glOrthof(0, across, down, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  if (turn == 1) { /* Home button on the right: the scene's top is the screen's right edge */
    glTranslatef(across, 0, 0);
    glRotatef(90, 0, 0, 1);
  } else if (turn == -1) {
    glTranslatef(0, down, 0);
    glRotatef(-90, 0, 0, 1);
  }
  glDisable(GL_DEPTH_TEST);
  glEnableClientState(GL_VERTEX_ARRAY);
  glEnable(GL_BLEND);

  /* 1. The sky, its stars, and the sun and moon, behind everything. */
  begin_shapes();
  draw_sky(top, horizon);
  if (light.stars > 0.01 && dull < 0.98) {
    GLubyte colours[STARS * 4];
    for (int i = 0; i < STARS; i++) put_colour(colours + i * 4, 1, 1, 1, light.stars * (1 - dull) * (0.55 + 0.45 * sin(wall * 1.7 + i)));
    glPointSize(1);
    glVertexPointer(2, GL_FLOAT, 0, scene->stars);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, colours);
    glDrawArrays(GL_POINTS, 0, STARS);
  }
  kaps_city_place sun_at = kaps_city_sun_place(minutes, rises[0], rises[1], &frame);
  kaps_city_place moon_at = kaps_city_moon_place(minutes, rises[2], rises[3], &frame);
  end_shapes();
  if (sun_at.height > -4) draw_sun(sun_at, (1 - 0.85 * dull) * (1 - grey.share));
  const double phase = today != NULL && kaps_om_has(today->moon_phase) ? today->moon_phase : 0.62;
  const kaps_city_moon_light moon = kaps_city_moon_light_of(sun, sky_now);
  if (moon_at.height > 0 && moon.behind > 0) draw_moon(moon_at, phase, moon.behind);
  begin_shapes();
  if (sky_now->fog > 0) { /* the sky's own haze: behind the clouds and the clock */
    GLfloat points[16], within[16];
    GLubyte colours[32];
    fog_rows(points, within, colours, horizon, slate, sky_now->fog, 0.7);
    glVertexPointer(2, GL_FLOAT, 0, points);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, colours);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  }
  if (cover > 0.7) { /* an overcast deck behind the cloud shapes */
    const double deck[4] = {slate[0] * 1.1, slate[1] * 1.1, slate[2] * 1.1, fmin(1, (cover - 0.7) * 2.6) * (1 - grey.share)};
    draw_fan(scene->width / 2, 0, scene->width, scene->height * 0.5, 0, M_PI, deck, deck);
  }
  end_shapes();
  if (grey.glow > 0) draw_sun_glow(sun_at, grey.glow);

  /* 2. Clouds drift behind the buildings: separate shapes at three depths, the near ones faster. */
  if (cover > 0.02 && scene->cloud_shape_count > 0) {
    double cloud_tint[3][3]; /* one colour for each depth */
    for (int depth = 0; depth < 3; depth++) {
      kaps_city_cloud_tint(ambient, light.lights, sky_now, depth, cloud_tint[depth]);
      for (int i = 0; i < 3; i++) cloud_tint[depth][i] += (grey.clouds[depth][i] - cloud_tint[depth][i]) * grey.share;
    }
    kaps_city_cloud field[KAPS_CITY_MAX_CLOUDS];
    size_t count = kaps_city_cloud_field(wall, cover, &frame, scene->cloud_shape_count, field, KAPS_CITY_MAX_CLOUDS);
    static const double strength[3] = {0.8, 0.92, 1};
    for (size_t i = 0; i < count; i++) {
      const city_rect shape = scene->cloud_shapes[field[i].shape];
      /* The sheet is half the size the rules measure clouds in. */
      const city_rect at = {(GLfloat)field[i].x, (GLfloat)field[i].y, (GLfloat)(shape.w * 2 * field[i].scale * 0.55), (GLfloat)(shape.h * 2 * field[i].scale * 0.55)};
      const double solid = strength[field[i].depth] * (1 - 0.25 * grey.share); /* softer edges in a grey sky */
      set_colour(cloud_tint[field[i].depth], solid, solid);
      draw_sprite(&scene->clouds, shape, at);
    }
    /* What shines through a cloud that crosses the sun or the moon. */
    if (grey.glow > 0) draw_sun_glow(sun_at, grey.glow * 0.5);
    if (moon_at.height > 0 && moon.through > 0) draw_moon(moon_at, phase, moon.through);
  }

  /* 3. The clock stands in the sky, so the city is drawn over it. It shows the iPod's own time. */
  time_t stamp = time(NULL);
  struct tm local;
  localtime_r(&stamp, &local);
  if (local.tm_min != shownMinute) {
    make_clock(local.tm_hour, local.tm_min, KapsUses24HourClock());
    shownMinute = local.tm_min;
  }
  glColor4f(1, 1, 1, 1);
  const city_rect clock_at = {scene->width - scene->clock_w + 4, scene->height * scene->clock_base - scene->clock_h + 12, scene->clock_w, scene->clock_h};
  const city_rect clock_on = {0, 0, scene->clock_w, scene->clock_h};
  draw_sprite(&scene->clock, clock_on, clock_at);

  /* 4. The city: the day picture under the hour's tint, then the night picture added. */
  const city_rect whole = {0, 0, scene->width, scene->height};
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  set_colour(ambient, 1, 1);
  draw_part(&scene->colour, whole);
  /* In rain or snow the same drawing, painted wet or white, comes in over it. */
  if (wetness > 0.004) draw_plate(&scene->rain, ambient, wetness);
  if (whiteness > 0.004) draw_plate(&scene->snow, ambient, whiteness);
  /* The night picture has a snowy version too: by night the tint is black, and snow would vanish with the rest. */
  const kaps_city_night night = kaps_city_night_pictures(light.lights, scene->have_snow_night ? whiteness : 0);
  glBlendFunc(GL_ONE, GL_ONE);
  if (night.dry > 0.004) {
    glColor4f((GLfloat)night.dry, (GLfloat)night.dry, (GLfloat)night.dry, 1);
    draw_part(&scene->lights, whole);
  }
  if (night.snowy > 0.004) {
    glColor4f((GLfloat)night.snowy, (GLfloat)night.snowy, (GLfloat)night.snowy, 1);
    draw_part(&scene->snow_night, whole);
  }
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

  /* 5. The billboards: lit panels with a number each. */
  if (billboards) {
    for (int i = 0; i < scene->board_count; i++) {
      double value = NAN, colour[3] = {0, 0, 0};
      char text[8];
      if (scene->boards[i].shows == KAPS_CITY_SHOWS_TEMPERATURE && forecast != NULL && kaps_om_has(kaps_city_panel_celsius(&forecast->current))) {
        const double celsius = kaps_city_panel_celsius(&forecast->current);
        kaps_city_temperature_colour(celsius, colour); /* the colour follows the warmth, the number the chosen units */
        value = kaps_weather_temperature(celsius, weather.units);
      }
      kaps_city_panel_text(scene->boards[i].shows, value, text, sizeof text);
      if (text[0] == '\0') continue;
      if (strcmp(text, scene->boards[i].text) != 0 || memcmp(colour, scene->boards[i].colour, sizeof colour) != 0) {
        make_board(i, text, colour);
        snprintf(scene->boards[i].text, sizeof scene->boards[i].text, "%s", text);
        memcpy(scene->boards[i].colour, colour, sizeof colour);
      }
      const double lit = fmin(1, 0.55 + fmax(fmax(ambient[0], ambient[1]), ambient[2]) * 0.45 + light.lights * 0.4);
      const GLfloat within[] = {0, 0, scene->boards[i].face.across, 0, 0, scene->boards[i].face.down, scene->boards[i].face.across, scene->boards[i].face.down};
      glColor4f((GLfloat)lit, (GLfloat)lit, (GLfloat)lit, 1);
      glBindTexture(GL_TEXTURE_2D, scene->boards[i].face.name);
      glVertexPointer(2, GL_FLOAT, 0, scene->boards[i].corners);
      glTexCoordPointer(2, GL_FLOAT, 0, within);
      glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
  }

  /* 6. Traffic: cars loop the avenue and pass behind whatever stands over the road. */
  const double out = kaps_city_traffic(light.lights);
  for (int i = 0; i < scene->car_count; i++) {
    const city_mover *car = &scene->cars[i];
    for (int twin = 0; twin < 2; twin++) {
      if (scatter(car->id + twin * 100, 9) > out) continue;
      const double rest_y = car->at.y + car->at.h;
      const kaps_city_point base = kaps_city_car_place(wall, car->at.x, rest_y, car->direction, twin ? car->twin : car->head, scene->vanish_x, scene->vanish_y, scene->height);
      const city_rect at = {(GLfloat)base.x, (GLfloat)(base.y - car->at.h * base.scale), (GLfloat)(car->at.w * base.scale), (GLfloat)(car->at.h * base.scale)};
      if (at.y > scene->height || at.x > scene->width || at.w < 1) continue;
      set_colour(tint, 1, 1);
      draw_sprite(&scene->movers, car->on_sheet, at);
      const GLfloat reach = light.lights > 0.3 ? at.w * 0.7f : 0;
      if (reach > 0) { /* headlights: a warm pool ahead of the car, down the screen when it drives toward the balcony */
        const double pool_in[4] = {1, 0.94, 0.78, 0.55 * light.lights}, pool_out[4] = {1, 0.94, 0.78, 0};
        begin_shapes();
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        draw_fan(at.x + at.w / 2, car->direction < 0 ? at.y + at.h : at.y, reach, reach * 0.7, 0, 2 * M_PI, pool_in, pool_out);
        end_shapes();
      }
      city_rect cover_at = {floorf(at.x - reach), floorf(at.y - reach), ceilf(at.w + reach * 2) + 1, ceilf(at.h + reach * 2) + 1};
      if (cover_at.x < 0) cover_at.x = 0;
      if (cover_at.y < 0) cover_at.y = 0;
      if (cover_at.x + cover_at.w > scene->width) cover_at.w = scene->width - cover_at.x;
      if (cover_at.y + cover_at.h > scene->height) cover_at.h = scene->height - cover_at.y;
      if (cover_at.w > 0 && cover_at.h > 0) draw_city_again(cover_at, &scene->road, YES, ambient, light.lights, wetness, whiteness);
    }
  }
  set_colour(tint, 1, 1);
  for (int i = 0; i < scene->still_count; i++) {
    if (scatter(scene->still[i].id, 9) > out) continue;
    draw_sprite(&scene->movers, scene->still[i].on_sheet, scene->still[i].at);
  }

  /* 7. The train: one stands through the minute, leaves as it turns, and the next comes up the line. */
  double along[2];
  size_t trains = kaps_city_trains(fmod(wall, 60), along);
  for (size_t i = trains; i-- > 0;) {
    set_colour(tint, 1, 1);
    draw_train(along[i]);
    if (light.lights > 0.2) { /* its windows glow a little at night */
      glBlendFunc(GL_ONE, GL_ONE);
      const GLfloat glow = (GLfloat)(light.lights * 0.18);
      glColor4f(glow, glow, glow, glow);
      draw_train(along[i]);
      glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
  }

  /* 8. Fog lies over the city, thickest toward the skyline. It is drawn through the
   * city's own cut-out, so the sky and the clock standing in it stay clear of it. */
  if (sky_now->fog > 0) {
    GLfloat points[16], within[16];
    GLubyte colours[32];
    fog_rows(points, within, colours, horizon, slate, sky_now->fog, 1);
    glBindTexture(GL_TEXTURE_2D, scene->colour.name);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_REPLACE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, GL_PRIMARY_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, GL_PRIMARY_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_ALPHA, GL_TEXTURE);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
    glEnableClientState(GL_COLOR_ARRAY);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glVertexPointer(2, GL_FLOAT, 0, points);
    glTexCoordPointer(2, GL_FLOAT, 0, within);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, colours);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 8);
    glDisableClientState(GL_COLOR_ARRAY);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  }

  /* 9. The balcony again, in front of everything in the street, with its string lights. */
  draw_city_again(scene->front_at, &scene->front, NO, ambient, light.lights, wetness, whiteness);
  if (light.strings > 0.01) {
    glBlendFunc(GL_ONE, GL_ONE);
    const GLfloat on = (GLfloat)light.strings;
    glColor4f(on, on, on, 1);
    const city_rect on_sheet = {0, 0, scene->strings_at.w, scene->strings_at.h};
    draw_sprite(&scene->strings, on_sheet, scene->strings_at);
    draw_sprite(&scene->strings, on_sheet, scene->strings_at);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  }

  /* 10. The pet rests on its cushion: a still drawing, lit like everything else. */
  if (scene->have_pet) {
    set_colour(tint, 1, 1);
    draw_sprite(&scene->pet, scene->pet_on_sheet, scene->pet_at);
  }

  /* 11. Rain and snow fall in front of it all. */
  if (sky_now->wet > 0) {
    enum { DROPS = 150 };
    GLfloat points[DROPS * 4];
    GLubyte colours[DROPS * 8];
    int count = (int)fmin(DROPS, 95 * sky_now->wet);
    for (int i = 0; i < count; i++) {
      double x = fmod(scatter(i, 1) * (scene->width + 60) - wall * 40, scene->width + 60);
      if (x < 0) x += scene->width + 60;
      x -= 30;
      double y = fmod(scatter(i, 2) * scene->height + wall * (520 + scatter(i, 3) * 240), scene->height);
      points[i * 4] = (GLfloat)x;
      points[i * 4 + 1] = (GLfloat)y;
      points[i * 4 + 2] = (GLfloat)(x - 2.5);
      points[i * 4 + 3] = (GLfloat)(y + 11);
      put_colour(colours + i * 8, 0.80, 0.86, 0.94, 0.32 + 0.2 * flash);
      put_colour(colours + i * 8 + 4, 0.80, 0.86, 0.94, 0.32 + 0.2 * flash);
    }
    begin_shapes();
    glLineWidth(1);
    glVertexPointer(2, GL_FLOAT, 0, points);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, colours);
    glDrawArrays(GL_LINES, 0, count * 2);
    end_shapes();
  }
  if (sky_now->snow > 0) {
    enum { FLAKES = 120 };
    GLfloat points[FLAKES * 2];
    GLubyte colours[FLAKES * 4];
    for (int i = 0; i < FLAKES; i++) {
      points[i * 2] = (GLfloat)fmod(scatter(i, 1) * scene->width + sin(wall * 0.8 + i) * 9 + wall * 6, scene->width);
      points[i * 2 + 1] = (GLfloat)fmod(scatter(i, 2) * scene->height + wall * (22 + scatter(i, 3) * 26), scene->height);
      put_colour(colours + i * 4, 1, 1, 1, 0.9);
    }
    begin_shapes();
    glPointSize(2);
    glVertexPointer(2, GL_FLOAT, 0, points);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, colours);
    glDrawArrays(GL_POINTS, 0, FLAKES);
    end_shapes();
  }

  /* 12. The forecast card, on top of everything. Its picture is redrawn only when what it says changes;
   * sliding it only moves the picture, and what is under the screen's bottom edge is not seen. */
  unsigned int state = (unsigned int)shown + 8u * (unsigned int)days + 97u * (unsigned int)[weather.city hash];
  for (int day = 0; day < days; day++) {
    state = state * 31u + (unsigned int)week[day];
    for (const char *p = said[day].name; *p; p++) state = state * 31u + (unsigned char)*p;
    for (const char *p = said[day].high; *p; p++) state = state * 31u + (unsigned char)*p;
    for (const char *p = said[day].low; *p; p++) state = state * 31u + (unsigned char)*p;
  }
  if (state != stripState || scene->strip.name == 0) {
    make_strip(week, said, days, shown, weather.city);
    stripState = state;
  }
  glColor4f(1, 1, 1, 1);
  const double open = kaps_city_drawer(drawerFrom, drawerOpening, wall - drawerAt);
  const kaps_city_card card_now = kaps_city_card_of(scene->width, scene->height, scene->pet_right, scene->name_w, open);
  const kaps_city_card *card = &card_now;
  /* Whole pixels, so the glass's rim stays sharp while it slides. */
  const GLfloat card_top = roundf((GLfloat)card->y), tab_h = (GLfloat)card->tab_h;
  const city_rect strip_on = {0, 0, ceilf((GLfloat)card->w), ceilf(tab_h + (GLfloat)card->h)};
  draw_sprite(&scene->strip, strip_on, (city_rect){(GLfloat)card->x, card_top - tab_h, strip_on.w, strip_on.h});

  /* 13. At the top of the card, what it is like out now: a line that sits in the middle when it fits and
   * scrolls when it is longer than its box. */
  static double worded = -100; /* the words are put together every few seconds, not every frame */
  if (tickerState == 0 || scene->ticker.name == 0 || wall - worded >= 5 || wall < worded) {
    worded = wall;
    kaps_buf line;
    kaps_buf_init(&line);
    NSString *words = kaps_conditions_text(forecast, today, weather.units, &line) == 0 ? [NSString stringWithUTF8String:kaps_buf_cstr(&line)] : nil;
    kaps_buf_free(&line);
    const unsigned int said_now = [words length] > 0 ? (unsigned int)[words hash] | 1u : 0;
    if (said_now != 0 && (said_now != tickerState || scene->ticker.name == 0)) make_ticker(words);
    tickerState = said_now;
  }
  if (tickerState != 0 && scene->ticker.name != 0 && open > 0) {
    const GLfloat from = (GLfloat)(card->x + card->pad), to = (GLfloat)(card->x + card->w - card->pad);
    const GLfloat y = card_top + roundf((GLfloat)(card->line_y - card->y) + ((GLfloat)card->line_h - (scene->ticker_h - 3)) / 2);
    if (scene->ticker_w <= to - from) {
      draw_ticker_at(roundf((from + to - scene->ticker_w) / 2), y, from, to);
    } else {
      const GLfloat gap = 36;
      const GLfloat moved = (GLfloat)kaps_city_marquee(wall, scene->ticker_w, to - from, gap, 22);
      draw_ticker_at(from - moved, y, from, to);
      draw_ticker_at(from - moved + scene->ticker_w + gap, y, from, to);
    }
  }

  glBindRenderbufferOES(GL_RENDERBUFFER_OES, colorbuffer);
  [context presentRenderbuffer:GL_RENDERBUFFER_OES];
#ifdef KAPS_DEV
  frames++;
#endif
}

/* Developer builds note how fast the real scene runs: frames drawn over ten seconds. */
- (void)measureSpeed {
#ifdef KAPS_DEV
  if (measured || !running) return;
  if (measureStart == 0) {
    measureStart = CFAbsoluteTimeGetCurrent();
    frames = 0;
    [self performSelector:@selector(measureSpeed) withObject:nil afterDelay:10];
    return;
  }
  measured = YES;
  double seconds = CFAbsoluteTimeGetCurrent() - measureStart;
  glFinish();
  CFAbsoluteTime start = CFAbsoluteTimeGetCurrent();
  for (int i = 0; i < 10; i++) {
    [self draw];
    glFinish();
  }
  double each = (CFAbsoluteTimeGetCurrent() - start) / 10 * 1000;
  NSString *report = [NSString stringWithFormat:@"surface %d x %d\nthe scene ran at %.1f frames a second over %.0f seconds\none frame takes %.1f ms to draw\n",
                                                backingWidth, backingHeight, frames / seconds, seconds, each];
  [report writeToFile:@"/var/mobile/Library/Caches/kaps-city-speed.txt" atomically:YES encoding:NSUTF8StringEncoding error:NULL];
#endif
}

@end
