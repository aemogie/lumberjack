#define _GNU_SOURCE
#include "wlw.c"
#include <string.h>
#include <stdio.h>
#include <sys/mman.h>
#include <linux/input.h>

static wlw_word should_stop;
static wlw_word compositor;
static wlw_word seat;
static wlw_word surface;
static wlw_word wm_base;
static wlw_word shm;
static wlw_word width, height;
static wlw_word pending_width = 512, pending_height = 512;

static struct
{
  wlw_word pool;
  wlw_word buffer;
  int fd;
  int cap;
  uint32_t *fb;
} face;

static void
on_error (const struct wlw_untyped *msgs, int n)
{
  const struct wl_display_e_error *error = (const void *) &msgs[0];
  const char *obj_name =
    wlw_interface_names[wlw_typeof[error->object_id]].str;
  assert (n == 1);
  fprintf (stderr, "wl error (%s.%d): %s\n", obj_name, error->code,
           error->message.str);
  exit (error->code);
}

static void
initialise_everything (void)
{
  struct
  {
    /* -- getting input */
    struct wl_seat_r_get_keyboard keyboard;
    /* -- putting a thing on the screen */
    struct wl_compositor_r_create_surface surface;
    struct xdg_wm_base_r_get_xdg_surface xdg_surface;
    struct xdg_surface_r_get_toplevel toplevel;
    struct wl_shm_r_create_pool pool;
    struct wl_shm_pool_r_create_buffer buffer;
    /* no dynamism needed, we know the exact string */
      xdg_toplevel_rdyn_set_title_buf (sizeof ("lumberjack")) title;
    struct wl_surface_r_commit commit;
  } tx = { 0 };

  tx.keyboard.hdr =
    wlw_make_header (seat, sizeof (tx.keyboard), wl_seat_r_get_keyboard_op);
  tx.keyboard.id = wlw_genid (wl_keyboard_i);

  tx.surface.hdr = wlw_make_header (compositor, sizeof (tx.surface),
                                    wl_compositor_r_create_surface_op);
  tx.surface.id = wlw_genid (wl_surface_i);
  surface = tx.surface.id;

  tx.xdg_surface.hdr =
    wlw_make_header (wm_base, sizeof (tx.xdg_surface),
                     xdg_wm_base_r_get_xdg_surface_op);
  tx.xdg_surface.id = wlw_genid (xdg_surface_i);
  tx.xdg_surface.surface = tx.surface.id;

  tx.toplevel.hdr =
    wlw_make_header (tx.xdg_surface.id, sizeof (tx.toplevel),
                     xdg_surface_r_get_toplevel_op);
  tx.toplevel.id = wlw_genid (xdg_toplevel_i);

  face.cap = pending_width * pending_height * 4;
  face.fd = memfd_create ("wl_shm", MFD_CLOEXEC);
  ftruncate (face.fd, face.cap);
  face.fb =
    mmap (NULL, face.cap, PROT_READ | PROT_WRITE, MAP_SHARED, face.fd, 0);
  memset (face.fb, 0xFF, face.cap);     /* clear */

  tx.pool.hdr =
    wlw_make_header (shm, sizeof (tx.pool), wl_shm_r_create_pool_op);
  tx.pool.id = wlw_genid (wl_shm_pool_i);
  tx.pool.size = face.cap;
  face.pool = tx.pool.id;

  tx.buffer.hdr =
    wlw_make_header (face.pool, sizeof (tx.buffer),
                     wl_shm_pool_r_create_buffer_op);
  tx.buffer.id = wlw_genid (wl_buffer_i);
  tx.buffer.offset = 0;
  tx.buffer.width = pending_width;
  tx.buffer.height = pending_height;
  tx.buffer.stride = pending_width * 4;
  tx.buffer.format = wl_shm_format_argb8888;
  face.buffer = tx.buffer.id;

  tx.title.hdr = wlw_make_header (tx.toplevel.id, sizeof (tx.title),
                                  xdg_toplevel_r_set_title_op);
  tx.title.title.len = sizeof ("lumberjack");
  memcpy (tx.title.title.str, "lumberjack", sizeof ("lumberjack"));

  tx.commit.hdr = wlw_make_header (tx.surface.id, sizeof (tx.commit),
                                   wl_surface_r_commit_op);

  {
    /* the ugliest syscall so far ive had to use.  the macros are
       mainly just alignment to size_t. */

    struct msghdr prep = { 0 };
    struct iovec iov[1];        /* 1 singular iovec */
    struct cmsghdr *cmsg = NULL;

    /* just alloacting (struct cmsghdr + int fd), both aligned to size_t  */
    char buf[CMSG_SPACE (sizeof (face.fd))] = { 0 };

    iov[0].iov_base = &tx;
    iov[0].iov_len = sizeof (tx);
    prep.msg_iov = iov;
    prep.msg_iovlen = sizeof (iov) / sizeof (*iov);

    prep.msg_control = buf;
    prep.msg_controllen = sizeof (buf);

    /* it basically just dereferences prep.msg_control, which is buf */
    cmsg = CMSG_FIRSTHDR (&prep);
    cmsg->cmsg_level = SOL_SOCKET;
    cmsg->cmsg_type = SCM_RIGHTS;
    cmsg->cmsg_len = CMSG_LEN (sizeof (face.fd));
    /* CMSG_DATA(cmsg) should be just (void*)(cmsg[1]),
       aka (void*)((struct cmsghdr*)buf)[1]
       aka take buf, skip the header */
    memcpy (CMSG_DATA (cmsg), &face.fd, sizeof (face.fd));

    sendmsg (wlw_sockfd, &prep, 0);
  }
}

static void
on_registry_global (const struct wlw_untyped *msgs, int n)
{
  const struct wlw_untyped *msg;
  while ((msg = wlw_iter_next (&msgs, &n)))
    {
      struct wl_registry_e_global_ptrs ptrs = wl_registry_e_global (msg);
      const char *iname = ptrs.interface->str;

      if (!compositor
          && !strcmp (iname, wlw_interface_names[wl_compositor_i].str))
        compositor =
          wl_registry_r_bind (msg->hdr.object, wl_compositor_i, ptrs);
      else if (!seat && !strcmp (iname, wlw_interface_names[wl_seat_i].str))
        seat = wl_registry_r_bind (msg->hdr.object, wl_seat_i, ptrs);
      else if (!wm_base
               && !strcmp (iname, wlw_interface_names[xdg_wm_base_i].str))
        wm_base = wl_registry_r_bind (msg->hdr.object, xdg_wm_base_i, ptrs);
      else if (!shm && !strcmp (iname, wlw_interface_names[wl_shm_i].str))
        shm = wl_registry_r_bind (msg->hdr.object, wl_shm_i, ptrs);
    }

  if (compositor && seat && wm_base && shm)
    initialise_everything ();
}

static void
on_toplevel_configure (const struct wlw_untyped *msgs, int n)
{
  const struct xdg_toplevel_e_configure *event =
    (const void *) &msgs[0].payload;
  assert (n == 1);
  if (event->width)
    pending_width = event->width;
  if (event->height)
    pending_height = event->height;
}

static void
resize_window (void)
{
  struct
  {
    struct wl_shm_pool_r_resize resize;
    struct wl_buffer_r_destroy destroy;
    struct wl_shm_pool_r_create_buffer buffer;
    struct wl_surface_r_attach attach;
    struct wl_surface_r_damage_buffer damage;
    struct wl_surface_r_commit commit;
  } tx;
  int new_size = pending_width * pending_height * 4;
  int needs_resize /* wrt backing buffer */  = new_size > face.cap;

  if (needs_resize)
    {
      ftruncate (face.fd, new_size);
      face.fb = mremap (face.fb, face.cap, new_size, MREMAP_MAYMOVE);
      face.cap = new_size;

      tx.resize.hdr =
        wlw_make_header (face.pool, sizeof (tx.resize),
                         wl_shm_pool_r_resize_op);
      tx.resize.size = face.cap;
    }

  {
    unsigned int b;
    for (b = 0; b < pending_width * pending_height; b++)
      face.fb[b] = 0xFF00FF00 | (0xFF * b / (pending_width * pending_height));
  }

  tx.destroy.hdr =
    wlw_make_header (face.buffer, sizeof (tx.destroy),
                     wl_buffer_r_destroy_op);

  tx.buffer.hdr =
    wlw_make_header (face.pool, sizeof (tx.buffer),
                     wl_shm_pool_r_create_buffer_op);
  tx.buffer.id = face.buffer;
  tx.buffer.offset = 0;
  tx.buffer.width = pending_width;
  tx.buffer.height = pending_height;
  tx.buffer.stride = pending_width * 4;
  tx.buffer.format = wl_shm_format_argb8888;

  tx.attach.hdr =
    wlw_make_header (surface, sizeof (tx.attach), wl_surface_r_attach_op);
  tx.attach.buffer = face.buffer;
  tx.attach.x = 0;
  tx.attach.y = 0;

  tx.damage.hdr =
    wlw_make_header (surface, sizeof (tx.damage),
                     wl_surface_r_damage_buffer_op);
  tx.damage.x = 0;
  tx.damage.y = 0;
  tx.damage.width = pending_width;
  tx.damage.height = pending_height;

  tx.commit.hdr =
    wlw_make_header (surface, sizeof (tx.commit), wl_surface_r_commit_op);

  width = pending_width;
  height = pending_height;

  if (needs_resize)
    write (wlw_sockfd, (char *) &tx, sizeof (tx));
  else
    write (wlw_sockfd, ((char *) &tx) + sizeof (tx.resize),
           sizeof (tx) - sizeof (tx.resize));
}

static void
on_configure (const struct wlw_untyped *msgs, int n)
{
  const struct xdg_surface_e_configure *event =
    (const void *) &msgs[0].payload;
  struct xdg_surface_r_ack_configure request;
  assert (n == 1);

  request.hdr =
    wlw_make_header (msgs[0].hdr.object, sizeof (request),
                     xdg_surface_r_ack_configure_op);
  request.serial = event->serial;
  write (wlw_sockfd, &request, sizeof (request));

  if (width != pending_width || height != pending_height)
    resize_window ();
}

static void
on_ping (const struct wlw_untyped *msgs, int n)
{
  struct xdg_wm_base_e_ping *ping = (void *) &msgs[0].payload;
  struct xdg_wm_base_r_pong pong;
  assert (n == 1);
  pong.hdr =
    wlw_make_header (msgs[0].hdr.object, sizeof (pong),
                     xdg_wm_base_r_pong_op);
  pong.serial = ping->serial;
  write (wlw_sockfd, &pong, sizeof (pong));
}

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

static void
on_fallback (const struct wlw_untyped *msgs, int n)
{
  enum wlw_interface interface = wlw_typeof[msgs[0].hdr.object];
  uint16_t opcode = wlw_get_opcode (&msgs[0].hdr);

  switch (interface << 16 | opcode)
    {
    case (wl_shm_i << 16 | wl_shm_e_format_op):
    case (wl_display_i << 16 | wl_display_e_delete_id_op):
    case (wl_seat_i << 16 | wl_seat_e_name_op):
    case (wl_seat_i << 16 | wl_seat_e_capabilities_op):
    case (wl_surface_i << 16 | wl_surface_e_preferred_buffer_scale_op):
    case (wl_surface_i << 16 | wl_surface_e_preferred_buffer_transform_op):
    case (wl_buffer_i << 16 | wl_buffer_e_release_op):
    case (xdg_toplevel_i << 16 | xdg_toplevel_e_wm_capabilities_op):
    case (wl_keyboard_i << 16 | wl_keyboard_e_keymap_op):
    case (wl_keyboard_i << 16 | wl_keyboard_e_repeat_info_op):
    case (wl_keyboard_i << 16 | wl_keyboard_e_modifiers_op):
    case (wl_keyboard_i << 16 | wl_keyboard_e_enter_op):
    case (wl_keyboard_i << 16 | wl_keyboard_e_leave_op):
      break;
    default:
      fprintf (stderr, "ignored %d events: %s.%d\n", n,
               wlw_interface_names[interface].str, opcode);
    }
}

int
main (void)
{
  wlw_register (wl_display_i, wl_display_e_error_op, on_error);
  wlw_register (wl_registry_i, wl_registry_e_global_op, on_registry_global);
  wlw_register (xdg_surface_i, xdg_surface_e_configure_op, on_configure);
  wlw_register (xdg_toplevel_i, xdg_toplevel_e_configure_op,
                on_toplevel_configure);
  wlw_register (xdg_toplevel_i, xdg_toplevel_e_close_op, on_close);
  wlw_register (xdg_wm_base_i, xdg_wm_base_e_ping_op, on_ping);
  wlw_register (wl_keyboard_i, wl_keyboard_e_key_op, on_key);
  wlw_dispatch_fallback = on_fallback;

  wlw_open ();
  {
    struct wl_display_r_get_registry msg;
    msg.hdr = wlw_make_header (1, sizeof (msg), wl_display_r_get_registry_op);
    msg.registry = wlw_genid (wl_registry_i);
    write (wlw_sockfd, &msg, sizeof (msg));
  }
  while (!should_stop)
    wlw_dispatch ();

  return 0;
}
