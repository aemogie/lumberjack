#include "wlw.c"

#include <stdio.h>
#include <stdbool.h>
#include <linux/input.h>

static unsigned char should_stop;
static wlw_word mods;

/* refer to linux/input-event-codes.h */
/* *INDENT-OFF* */
static const char scancode_to_ascii_base[] = "\0\0"
  "1234567890-=\0\t"
  "qwertyuiop[]\n\0"
  "asdfghjkl;'`\0\\"
  "zxcvbnm,./\0*\0 ";

static const char scancode_to_ascii_shifted[] = "\0\0"
  "!@#$%^&*()_+\0\t"
  "QWERTYUIOP{}\n\0"
  "ASDFGHJKL:\"~\0|"
  "ZXCVBNM<>?\0*\0 ";
/* *INDENT-ON* */

static unsigned char
scancode_to_ascii (wlw_word scancode, bool shifted)
{
  if (!shifted && scancode < sizeof (scancode_to_ascii_base)
      && scancode_to_ascii_base[scancode])
    return scancode_to_ascii_base[scancode];
  else if (shifted && scancode < sizeof (scancode_to_ascii_shifted)
           && scancode_to_ascii_shifted[scancode])
    return scancode_to_ascii_shifted[scancode];
  else
    return 0;
}


static void
on_key (const struct wlw_untyped *msgs, int n)
{
  /* seems i never get batches of keys, which basically was my main use case for batching */
  assert (n == 1);
  const struct wl_keyboard_e_key *key = (const void *) &msgs[0].payload;

  if (key->key == KEY_ESC)
    should_stop = key->state == wl_keyboard_key_state_released;
  else if (key->state != wl_keyboard_key_state_released)
    {
      unsigned char ascii =
        scancode_to_ascii (key->key, mods & wlw_keyboard_e_mod_shift);
      if (!ascii)
        return;
      putchar (ascii);
      fflush (stdout);
    }
}

static void
on_mod (const struct wlw_untyped *msgs, int n)
{
  assert (n == 1);

  struct wlw_keyboard_e_modifiers *msg = (void *) &msgs[0].payload;
  /* don't care how it's set, just that it is */
  mods = msg->mods_depressed | msg->mods_latched | msg->mods_locked;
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
  wlw_register (wl_keyboard_i, wl_keyboard_e_modifiers_op, on_mod);
  wlw_setup_basic_toplevel_hooks ();

  wlw_kickoff ();
  while (!should_stop)
    wlw_dispatch ();

  return 0;
}
