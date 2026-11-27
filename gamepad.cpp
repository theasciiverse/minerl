// Asciiverse: a gamepad beside the keyboard (gamepad.h).
//
// Linux: the kernel's joystick interface, /dev/input/js0 to js7, read
// without blocking. Only devices with gamepad or joystick buttons are
// taken (graphics tablets show up as joystick devices too). The button
// and axis maps from the driver say which button is which; where there are
// none (MINERL_JOYSTICK pointing at something that is not a device) the
// order of the Xbox pad driver is assumed. MINERL_JOYSTICK=path picks the
// device by hand.
//
// Elsewhere there is no pad yet: every function says so.

#include "gamepad.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>

static void (*PAD_LOG)(const char*) = NULL;

__attribute__((unused))
static void padlog(const char* fmt, ...)
{
  if (!PAD_LOG) {
    return;
  }
  char buf[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  PAD_LOG(buf);
}

void pad_set_log(void (*log)(const char* line))
{
  PAD_LOG = log;
}

bool is_pad_key(long ch)
{
  return ch >= PAD_A && ch <= PAD_START;
}

const char* pad_key_name(long ch)
{
  switch (ch) {
    case PAD_A:     return "A";
    case PAD_B:     return "B";
    case PAD_X:     return "X";
    case PAD_Y:     return "Y";
    case PAD_LB:    return "LB";
    case PAD_RB:    return "RB";
    case PAD_LT:    return "LT";
    case PAD_RT:    return "RT";
    case PAD_BACK:  return "Back";
    case PAD_START: return "Start";
    case PAD_UP:    return "up";
    case PAD_DOWN:  return "down";
    case PAD_LEFT:  return "left";
    case PAD_RIGHT: return "right";
  }
  return "?";
}

#ifdef __linux__

#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <sys/ioctl.h>
#include <linux/joystick.h>

static int FD = -1;
static bool HAVE_MAPS = false;
static unsigned short BTNMAP[KEY_MAX - BTN_MISC + 1];
static unsigned char AXMAP[ABS_CNT];
static int AXES[ABS_CNT];        // by axis code
static bool DPAD[4];             // up, down, left, right buttons
static long NEXT_SCAN = 0;       // when to look for a pad again
static long HELD = 0;            // the direction held (PAD_UP...)
static long NEXT_REPEAT = 0;
static long QUEUE[16];
static int QHEAD = 0, QTAIL = 0;

static const int STICK_DEAD   = 16000;
static const int REPEAT_FIRST = 260;  // ms before a held direction repeats
static const int REPEAT_EVERY = 110;  // then this often
static const int SCAN_EVERY   = 2000;

static long now_ms()
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static void push(long key)
{
  int next = (QTAIL + 1) % 16;
  if (next != QHEAD) {
    QUEUE[QTAIL] = key;
    QTAIL = next;
  }
}

static void close_pad(const char* why)
{
  if (FD >= 0) {
    close(FD);
    padlog("pad closed (%s)", why);
  }
  FD = -1;
  HELD = 0;
  memset(AXES, 0, sizeof(AXES));
  memset(DPAD, 0, sizeof(DPAD));
  NEXT_SCAN = now_ms() + SCAN_EVERY;
}

// A gamepad or joystick, not a tablet or something else with buttons
static bool is_gamepad(int fd)
{
  unsigned char nbuttons = 0;
  if (ioctl(fd, JSIOCGBUTTONS, &nbuttons) < 0) {
    return false;
  }
  if (ioctl(fd, JSIOCGBTNMAP, BTNMAP) < 0) {
    return false;
  }
  for (int i = 0; i < nbuttons; i++) {
    if (BTNMAP[i] >= BTN_JOYSTICK && BTNMAP[i] <= BTN_THUMBR) {
      return true;
    }
  }
  return false;
}

static bool open_pad(const char* path, bool by_hand)
{
  int fd = open(path, O_RDONLY | O_NONBLOCK);
  if (fd < 0) {
    return false;
  }
  HAVE_MAPS = is_gamepad(fd);
  if (!HAVE_MAPS && !by_hand) {
    close(fd);
    return false;
  }
  if (HAVE_MAPS) {
    unsigned char naxes = 0;
    ioctl(fd, JSIOCGAXES, &naxes);
    if (ioctl(fd, JSIOCGAXMAP, AXMAP) < 0) {
      HAVE_MAPS = false;
    }
  }
  char name[128] = "unknown";
  ioctl(fd, JSIOCGNAME(sizeof(name)), name);
  FD = fd;
  HELD = 0;
  memset(AXES, 0, sizeof(AXES));
  memset(DPAD, 0, sizeof(DPAD));
  padlog("pad opened: %s (%s)%s", path, name,
         HAVE_MAPS ? "" : ", no maps: Xbox pad order assumed");
  return true;
}

static void scan()
{
  long now = now_ms();
  if (FD >= 0 || now < NEXT_SCAN) {
    return;
  }
  NEXT_SCAN = now + SCAN_EVERY;
  const char* by_hand = getenv("MINERL_JOYSTICK");
  if (by_hand && *by_hand) {
    open_pad(by_hand, true);
    return;
  }
  for (int i = 0; i < 8; i++) {
    char path[32];
    snprintf(path, sizeof(path), "/dev/input/js%d", i);
    if (open_pad(path, false)) {
      return;
    }
  }
}

// The Xbox pad driver's order, for when the driver's maps are missing
static int button_code(int index)
{
  if (HAVE_MAPS) {
    return BTNMAP[index];
  }
  static const int xpad[] = { BTN_A, BTN_B, BTN_X, BTN_Y, BTN_TL, BTN_TR,
                              BTN_SELECT, BTN_START, BTN_MODE, BTN_THUMBL,
                              BTN_THUMBR };
  return (index < 11 ? xpad[index] : 0);
}

static int axis_code(int index)
{
  if (HAVE_MAPS) {
    return AXMAP[index];
  }
  static const int xpad[] = { ABS_X, ABS_Y, ABS_Z, ABS_RX, ABS_RY, ABS_RZ,
                              ABS_HAT0X, ABS_HAT0Y };
  return (index < 8 ? xpad[index] : -1);
}

static long button_key(int code)
{
  switch (code) {
    case BTN_A:      return PAD_A;
    case BTN_B:      return PAD_B;
    case BTN_X:      return PAD_X;
    case BTN_Y:      return PAD_Y;
    case BTN_TL:     return PAD_LB;
    case BTN_TR:     return PAD_RB;
    case BTN_TL2:    return PAD_LT;
    case BTN_TR2:    return PAD_RT;
    case BTN_SELECT: return PAD_BACK;
    case BTN_START:  return PAD_START;
  }
  // Plain joysticks: the first buttons in the usual order of cheap pads
  if (code >= BTN_TRIGGER && code <= BTN_BASE4) {
    static const long order[] = { PAD_A, PAD_B, PAD_X, PAD_Y, PAD_LB,
                                  PAD_RB, PAD_LT, PAD_RT, PAD_BACK,
                                  PAD_START };
    return order[code - BTN_TRIGGER];
  }
  return 0;
}

// Which way the pad points now: the d-pad first, then the stick
static long direction()
{
  int hx = AXES[ABS_HAT0X], hy = AXES[ABS_HAT0Y];
  if (DPAD[0] || hy < 0) return PAD_UP;
  if (DPAD[1] || hy > 0) return PAD_DOWN;
  if (DPAD[2] || hx < 0) return PAD_LEFT;
  if (DPAD[3] || hx > 0) return PAD_RIGHT;
  int x = AXES[ABS_X], y = AXES[ABS_Y];
  int ax = (x < 0 ? -x : x), ay = (y < 0 ? -y : y);
  if (ax < STICK_DEAD && ay < STICK_DEAD) {
    return 0;
  }
  if (ay >= ax) {
    return (y < 0 ? PAD_UP : PAD_DOWN);
  }
  return (x < 0 ? PAD_LEFT : PAD_RIGHT);
}

static void read_events()
{
  struct js_event ev;
  while (FD >= 0) {
    ssize_t n = read(FD, &ev, sizeof(ev));
    if (n != sizeof(ev)) {
      if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) {
        close_pad(n == 0 ? "end of input" : strerror(errno));
      }
      return;
    }
    bool init = (ev.type & JS_EVENT_INIT) != 0;
    int type = ev.type & ~JS_EVENT_INIT;
    if (type == JS_EVENT_BUTTON) {
      int code = button_code(ev.number);
      if (code >= BTN_DPAD_UP && code <= BTN_DPAD_RIGHT) {
        DPAD[code - BTN_DPAD_UP] = (ev.value != 0);
        continue;
      }
      long key = button_key(code);
      if (!init && ev.value && key) {
        padlog("pad button %d (0x%x) -> %s", ev.number, code,
               pad_key_name(key));
        push(key);
      }
    } else if (type == JS_EVENT_AXIS) {
      int code = axis_code(ev.number);
      if (code < 0 || code >= ABS_CNT) {
        continue;
      }
      int before = AXES[code];
      AXES[code] = ev.value;
      // Triggers on axes: pressed when they pass the middle
      if (!init && (code == ABS_Z || code == ABS_RZ) &&
          before <= 0 && ev.value > 0) {
        long key = (code == ABS_Z ? PAD_LT : PAD_RT);
        padlog("pad trigger -> %s", pad_key_name(key));
        push(key);
      }
    }
  }
}

bool pad_present()
{
  return FD >= 0;
}

int pad_fd()
{
  return FD;
}

long pad_poll()
{
  scan();
  read_events();
  if (QHEAD != QTAIL) {
    long key = QUEUE[QHEAD];
    QHEAD = (QHEAD + 1) % 16;
    return key;
  }
  long dir = (FD >= 0 ? direction() : 0);
  long now = now_ms();
  if (dir != HELD) {
    HELD = dir;
    if (dir) {
      padlog("pad %s", pad_key_name(dir));
      NEXT_REPEAT = now + REPEAT_FIRST;
      return dir;
    }
    return 0;
  }
  if (dir && now >= NEXT_REPEAT) {
    NEXT_REPEAT = now + REPEAT_EVERY;
    return dir;
  }
  return 0;
}

int pad_wait_ms()
{
  long now = now_ms();
  if (FD < 0) {
    long wait = NEXT_SCAN - now;
    return (wait < 0 ? 0 : (int)wait);
  }
  if (HELD) {
    long wait = NEXT_REPEAT - now;
    return (wait < 0 ? 0 : (int)wait);
  }
  return -1;
}

#else  // no pad support on this system yet

bool pad_present() { return false; }
int pad_fd() { return -1; }
long pad_poll() { return 0; }
int pad_wait_ms() { return -1; }

#endif
