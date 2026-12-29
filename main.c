#include "wlw.c"

#include <stdio.h>
#include <stdbool.h>
#include <linux/input.h>

static unsigned char should_stop;

/* refer to linux/input-event-codes.h */
/* *INDENT-OFF* */
static const char scancode_to_ascii[] = "\0"
  "\0001234567890-=\0"
  "\tqwertyuiop[]\n"
  "\0asdfghjkl;'`\0"
  "\\zxcvbnm,./\0*\0"
  " ";

static const char scancode_to_ascii_shifted[] = "\0"
  "\000!@#$%^&*()_+\0"
  "\tQWERTYUIOP{}\n"
  "\0ASDFGHJKL:\"~\0"
  "|ZXCVBNM<>?\0*\0"
  " ";
/* *INDENT-ON* */

static void
on_key (const struct wlw_untyped *msgs, int n)
{
  enum
  {
    lshift = 1 << 0,
    rshift = 1 << 1
  };
  const struct wl_keyboard_e_key *key = (const void *) &msgs[0].payload;
  static unsigned char shifted = 0;
  /* seems i never get batches of keys, which basically was my main use case for batching */
  assert (n == 1);

  if (key->key == KEY_LEFTSHIFT || key->key == KEY_RIGHTSHIFT)
    switch ((enum wl_keyboard_key_state) key->state)
      {
      case wl_keyboard_key_state_released:
        shifted &= key->key == KEY_LEFTSHIFT ? ~lshift : ~rshift;
        break;
      case wl_keyboard_key_state_repeated:
      case wl_keyboard_key_state_pressed:
        shifted |= key->key == KEY_LEFTSHIFT ? lshift : rshift;
        break;
      }
  else if (key->key == KEY_ESC)
    should_stop = key->state == wl_keyboard_key_state_released;
  else if (key->state == wl_keyboard_key_state_released)
    return;
  else if (!shifted && key->key < sizeof (scancode_to_ascii)
           && scancode_to_ascii[key->key])
    putchar (scancode_to_ascii[key->key]);
  else if (shifted && key->key < sizeof (scancode_to_ascii_shifted)
           && scancode_to_ascii_shifted[key->key])
    putchar (scancode_to_ascii_shifted[key->key]);
  fflush (stdout);
}

static void
on_close (const struct wlw_untyped *msgs, int n)
{
  should_stop = 1;
  (void) msgs;
  (void) n;
}

int
main (void)
{
  wlw_register (xdg_toplevel_i, xdg_toplevel_e_close_op, on_close);
  wlw_register (wl_keyboard_i, wl_keyboard_e_key_op, on_key);
  wlw_setup_basic_toplevel_hooks ();

  wlw_kickoff();
  while (!should_stop)
    wlw_dispatch ();

  return 0;
}
