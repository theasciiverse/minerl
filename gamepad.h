#ifndef _GAMEPAD_H_
#define _GAMEPAD_H_

// Asciiverse: a gamepad beside the keyboard. On Linux the pad is read
// through the kernel's joystick interface (/dev/input/js*), which needs no
// library, so the static build keeps working. The stick and the d-pad come
// out as the arrow keys (repeating while held); the buttons as the PAD_
// codes below, which each screen turns into its own keys.

#define PAD_A      0x4001
#define PAD_B      0x4002
#define PAD_X      0x4003
#define PAD_Y      0x4004
#define PAD_LB     0x4005
#define PAD_RB     0x4006
#define PAD_LT     0x4007
#define PAD_RT     0x4008
#define PAD_BACK   0x4009
#define PAD_START  0x400a
// Directions; input() hands them on as the arrow keys
#define PAD_UP     0x4011
#define PAD_DOWN   0x4012
#define PAD_LEFT   0x4013
#define PAD_RIGHT  0x4014

bool is_pad_key(long ch);
const char* pad_key_name(long ch);

// Where the session log goes (NULL: nowhere)
void pad_set_log(void (*log)(const char* line));

// True while a pad is plugged in and open
bool pad_present();

// The pad's file descriptor to wait on, or -1
int pad_fd();

// Reads what the pad has sent; returns one PAD_ code
// or 0 when there is none
long pad_poll();

// How long input may sleep before pad_poll needs calling again (a held
// direction repeating, or a look for a pad plugged in): milliseconds, or
// -1 for no limit
int pad_wait_ms();

#endif
