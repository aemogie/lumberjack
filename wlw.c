#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/mman.h>
#include <unistd.h>

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

#include <string.h>
#include <assert.h>

#ifndef _WLW_C
#define _WLW_C

static int wlw_sockfd = -1;

static void
wlw_open (void)
{
  const char *runtime_dir, *wayland_display;
  struct sockaddr_un addr = { 0 };

  addr.sun_family = AF_UNIX;
  runtime_dir = getenv ("XDG_RUNTIME_DIR");
  wayland_display = getenv ("WAYLAND_DISPLAY");

  if (runtime_dir == NULL || *runtime_dir == '\0')
    runtime_dir = "/run/user/1000";
  if (wayland_display == NULL || *wayland_display == '\0')
    wayland_display = "wayland-0";

  assert (strlen (runtime_dir) + 1 + strlen (wayland_display) + 1 <=
          sizeof (addr.sun_path) && "socket path is too long");

  strcat (addr.sun_path, runtime_dir);
  strcat (addr.sun_path, "/");
  strcat (addr.sun_path, wayland_display);

  wlw_sockfd = socket (AF_UNIX, SOCK_STREAM, 0);
  connect (wlw_sockfd, (const struct sockaddr *) &addr, sizeof (addr));
}

typedef uint32_t wlw_word;
#define wlw_bytes_to_words(bytes) ((bytes + 3) / 4)

struct wlw_string
{
  wlw_word len;
  char str[1];
};

#define wlw_stringbuf(buf_len) \
  struct { \
    wlw_word len; \
    char str[wlw_bytes_to_words(buf_len) * sizeof(wlw_word)]; \
  }

struct wlw_header
{
  wlw_word object;
  wlw_word size_opcode;         /* endian-aware */
};

static struct wlw_header
wlw_make_header (wlw_word object, uint16_t size, uint16_t opcode)
{
  struct wlw_header hdr;
  hdr.object = object;
  hdr.size_opcode = ((uint32_t) size << 16) | opcode;
  return hdr;
}

static uint16_t
wlw_get_size (const struct wlw_header *hdr)
{
  return hdr->size_opcode >> 16;
}

static uint16_t
wlw_get_opcode (const struct wlw_header *hdr)
{
  return hdr->size_opcode & ((1 << 16) - 1);
}


struct wlw_untyped
{
  struct wlw_header hdr;
  wlw_word payload[1];
};

static char reader_buf[1024];
static int reader_head = 0, reader_end = 0;

static void
_wlw_recv_refill ()
{
  /* compact */
  memmove (reader_buf, &reader_buf[reader_head], reader_end - reader_head);
  reader_end -= reader_head, reader_head = 0;

  reader_end +=
    read (wlw_sockfd, &reader_buf[reader_end],
          sizeof (reader_buf) - reader_end);
}

static const struct wlw_untyped *
wlw_peek (void)
{
  const struct wlw_untyped *msg =
    (const struct wlw_untyped *) &reader_buf[reader_head];
  if (reader_end - reader_head < (int) sizeof (struct wlw_header))
    return NULL;
  if (reader_end - reader_head < wlw_get_size (&msg->hdr))
    return NULL;
  return msg;
}

static const struct wlw_untyped *
wlw_recv (void)
{
  const struct wlw_untyped *msg;
  /* check if we atleast have a size: [object][size|opcode][...] */
  if (reader_end - reader_head < (int) sizeof (struct wlw_header))
    _wlw_recv_refill ();
  msg = (const struct wlw_untyped *) &reader_buf[reader_head];
  if (reader_end - reader_head < wlw_get_size (&msg->hdr))
    _wlw_recv_refill ();
  msg = (const struct wlw_untyped *) &reader_buf[reader_head];

  reader_head += wlw_get_size (&msg->hdr);
  return msg;
}

enum wl_display_interface
{
  wl_display_r_sync_op = 0,
  wl_display_r_get_registry_op,

  wl_display_e_error_op = 0,
  wl_display_e_delete_id_op,
  wl_display_e_len
};
enum wl_callback_interface
{
  wl_callback_e_done_op = 0,
  wl_callback_e_len
};
enum wl_registry_interface
{
  wl_registry_r_bind_op = 0,

  wl_registry_e_global_op = 0,
  wl_registry_e_len
};
enum wl_compositor_interface
{
  wl_compositor_r_create_surface_op = 0,
  wl_compositor_e_len = 1
};
enum wl_surface_interface
{
  wl_surface_r_destroy_op = 0,
  wl_surface_r_attach_op,
  wl_surface_r_damage_op,       /* looks deprecated */
  wl_surface_r_frame_op,
  wl_surface_r_set_opaque_region_op,
  wl_surface_r_set_input_region_op,
  wl_surface_r_commit_op,
  wl_surface_r_set_buffer_transform_op,
  wl_surface_r_set_buffer_scale_op,
  wl_surface_r_damage_buffer_op,

  wl_surface_e_enter_op = 0,
  wl_surface_e_leave_op,
  wl_surface_e_preferred_buffer_scale_op,
  wl_surface_e_preferred_buffer_transform_op,
  wl_surface_e_len
};
enum xdg_wm_base_interface
{
  xdg_wm_base_r_destroy_op = 0,
  xdg_wm_base_r_create_positioner_op,
  xdg_wm_base_r_get_xdg_surface_op,
  xdg_wm_base_r_pong_op,

  xdg_wm_base_e_ping_op = 0,
  xdg_wm_base_e_len
};
enum xdg_surface_interface
{
  xdg_surface_r_destroy_op = 0,
  xdg_surface_r_get_toplevel_op,
  xdg_surface_r_get_popup_op,
  xdg_surface_r_set_window_geometry_op,
  xdg_surface_r_ack_configure_op,

  xdg_surface_e_configure_op = 0,
  xdg_surface_e_len
};
enum xdg_toplevel_interface
{
  xdg_toplevel_r_destroy_op = 0,
  xdg_toplevel_r_set_parent_op,
  xdg_toplevel_r_set_title_op,
  xdg_toplevel_r_set_app_id_op,
  xdg_toplevel_r_show_window_menu_op,
  xdg_toplevel_r_move_op,
  xdg_toplevel_r_resize_op,
  xdg_toplevel_r_set_max_size_op,
  xdg_toplevel_r_set_min_size_op,
  xdg_toplevel_r_set_maximized_op,
  xdg_toplevel_r_unset_maximized_op,
  xdg_toplevel_r_set_fullscreen_op,
  xdg_toplevel_r_unset_fullscreen_op,
  xdg_toplevel_r_set_minimized_op,

  xdg_toplevel_e_configure_op = 0,
  xdg_toplevel_e_close_op,
  xdg_toplevel_e_configure_bounds_op,
  xdg_toplevel_e_wm_capabilities_op,
  xdg_toplevel_e_len
};
enum wl_seat_interface
{
  wl_seat_r_get_pointer_op = 0,
  wl_seat_r_get_keyboard_op,

  wl_seat_e_capabilities_op = 0,
  wl_seat_e_name_op,
  wl_seat_e_len
};
enum wl_keyboard_interface
{
  wl_keyboard_e_keymap_op = 0,
  wl_keyboard_e_enter_op,
  wl_keyboard_e_leave_op,
  wl_keyboard_e_key_op,
  wl_keyboard_e_modifiers_op,
  wl_keyboard_e_repeat_info_op,
  wl_keyboard_e_len
};
enum wl_shm_interface
{
  wl_shm_r_create_pool_op = 0,
  wl_shm_e_format_op = 0,
  wl_shm_e_len
};
enum wl_shm_pool_interface
{
  wl_shm_pool_r_create_buffer_op = 0,
  wl_shm_pool_r_destroy_op,
  wl_shm_pool_r_resize_op,
  wl_shm_pool_e_len = 1
};
enum wl_buffer_interface
{
  wl_buffer_r_destroy_op = 0,
  wl_buffer_e_release_op = 0,
  wl_buffer_e_len
};

enum wlw_interface
{
  wl_display_i,
  wl_callback_i,
  wl_registry_i,
  wl_compositor_i,
  wl_surface_i,
  xdg_wm_base_i,
  xdg_surface_i,
  xdg_toplevel_i,
  wl_seat_i,
  wl_keyboard_i,
  wl_shm_i,
  wl_shm_pool_i,
  wl_buffer_i,
  wlw_interfaces_len
};

static const struct
{
  const wlw_word len;
  const char str[16];
} wlw_interface_names[wlw_interfaces_len] = {
  { sizeof ("wl_display"), "wl_display" },
  { sizeof ("wl_callback"), "wl_callback" },
  { sizeof ("wl_registry"), "wl_registry" },
  { sizeof ("wl_compositor"), "wl_compositor" },
  { sizeof ("wl_surface"), "wl_surface" },
  { sizeof ("xdg_wm_base"), "xdg_wm_base" },
  { sizeof ("xdg_surface"), "xdg_surface" },
  { sizeof ("xdg_toplevel"), "xdg_toplevel" },
  { sizeof ("wl_seat"), "wl_seat" },
  { sizeof ("wl_keyboard"), "wl_keyboard" },
  { sizeof ("wl_shm"), "wl_shm" },
  { sizeof ("wl_shm_pool"), "wl_shm_pool" },
  { sizeof ("wl_buffer"), "wl_buffer" },
};

typedef void (*wlw_callback) (const struct wlw_untyped * msg, int n);
struct _wlw_dispatch_table
{
  wlw_callback wl_display[wl_display_e_len];
  wlw_callback wl_callback[wl_callback_e_len];
  wlw_callback wl_registry[wl_registry_e_len];
  wlw_callback wl_compositor[wl_compositor_e_len];
  wlw_callback wl_surface[wl_surface_e_len];
  wlw_callback xdg_wm_base[xdg_wm_base_e_len];
  wlw_callback xdg_surface[xdg_surface_e_len];
  wlw_callback xdg_toplevel[xdg_toplevel_e_len];
  wlw_callback wl_seat[wl_seat_e_len];
  wlw_callback wl_keyboard[wl_keyboard_e_len];
  wlw_callback wl_shm[wl_shm_e_len];
  wlw_callback wl_shm_pool[wl_shm_pool_e_len];
  wlw_callback wl_buffer[wl_buffer_e_len];
};

static union
{
  struct _wlw_dispatch_table as_struct;
  wlw_callback as_array[1];
} wlw_dispatch_table;

static const int wlw_dispatch_table_offsets[wlw_interfaces_len] = {
  offsetof (struct _wlw_dispatch_table, wl_display) / sizeof (wlw_callback),
  offsetof (struct _wlw_dispatch_table, wl_callback) / sizeof (wlw_callback),
  offsetof (struct _wlw_dispatch_table, wl_registry) / sizeof (wlw_callback),
  offsetof (struct _wlw_dispatch_table,
            wl_compositor) / sizeof (wlw_callback),
  offsetof (struct _wlw_dispatch_table, wl_surface) / sizeof (wlw_callback),
  offsetof (struct _wlw_dispatch_table, xdg_wm_base) / sizeof (wlw_callback),
  offsetof (struct _wlw_dispatch_table, xdg_surface) / sizeof (wlw_callback),
  offsetof (struct _wlw_dispatch_table, xdg_toplevel) / sizeof (wlw_callback),
  offsetof (struct _wlw_dispatch_table, wl_seat) / sizeof (wlw_callback),
  offsetof (struct _wlw_dispatch_table, wl_keyboard) / sizeof (wlw_callback),
  offsetof (struct _wlw_dispatch_table, wl_shm) / sizeof (wlw_callback),
  offsetof (struct _wlw_dispatch_table, wl_shm_pool) / sizeof (wlw_callback),
  offsetof (struct _wlw_dispatch_table, wl_buffer) / sizeof (wlw_callback),
};

static wlw_callback wlw_dispatch_fallback;

static void
wlw_register (enum wlw_interface interface, int opcode, wlw_callback cb)
{
  int entry = wlw_dispatch_table_offsets[interface] + opcode;
  wlw_dispatch_table.as_array[entry] = cb;
}

typedef wlw_word wlw_new_id;

static enum wlw_interface wlw_typeof[64];

static wlw_new_id
wlw_genid (enum wlw_interface interface)
{
  static wlw_word ctr = 1;
  ctr++;
  wlw_typeof[ctr] = interface;
  return ctr;
}

static const struct wlw_untyped *
wlw_iter_next (const struct wlw_untyped **msgs, int *n)
{
  const struct wlw_untyped *msg = *msgs;
  const char *in_bytes = (const char *) msg;
  (*n)--;
  if (*n == 0)
    return NULL;
  in_bytes += wlw_get_size (&msg->hdr);
  *msgs = (const struct wlw_untyped *) in_bytes;
  return msg;
}

static void
wlw_dispatch ()
{
  const struct wlw_untyped *base = wlw_recv (), *seek = NULL;
  int n = 1;
  enum wlw_interface interface = wlw_typeof[base->hdr.object];
  uint16_t opcode = wlw_get_opcode (&base->hdr);
  int entry = wlw_dispatch_table_offsets[interface] + opcode;
  wlw_callback cb = wlw_dispatch_table.as_array[entry];

  while ((seek = wlw_peek ())
         && wlw_typeof[seek->hdr.object] == interface
         && wlw_get_opcode (&seek->hdr) == opcode)
    {
      wlw_recv ();
      n++;
    }

  if (cb)
    cb (base, n);
  else if (wlw_dispatch_fallback)
    wlw_dispatch_fallback (base, n);
}

struct wl_display_r_get_registry
{
  struct wlw_header hdr;
  wlw_new_id registry;
};

struct wl_display_e_error
{
  struct wlw_header hdr;
  wlw_word object_id;
  wlw_word code;
  struct wlw_string message;
};

struct wl_registry_e_global_ptrs
{
  const wlw_word *name;
  const struct wlw_string *interface;
  const wlw_word *version;
};

static struct wl_registry_e_global_ptrs
wl_registry_e_global (const struct wlw_untyped *msg)
{
  struct wl_registry_e_global_ptrs ptrs;
  const wlw_word *reader = msg->payload;
  ptrs.name = reader++;
  ptrs.interface = (void *) reader;
  reader += 1 + wlw_bytes_to_words (ptrs.interface->len);
  ptrs.version = reader++;
  return ptrs;
}

static wlw_new_id
wl_registry_r_bind (wlw_word registry, enum wlw_interface interface,
                    struct wl_registry_e_global_ptrs ptrs)
{
  wlw_word id = wlw_genid (interface);
  struct
  {
    struct wlw_header hdr;
    wlw_word name;
    wlw_word iname_len;
    char iname_str[16];
    wlw_word version;
    wlw_new_id id;
  } max_msg;
  wlw_word *reader = (void *) &max_msg;

  reader += wlw_bytes_to_words (sizeof (struct wlw_header));
  *(reader++) = *ptrs.name;
  *(reader++) = wlw_interface_names[interface].len;
  memcpy (reader, wlw_interface_names[interface].str,
          wlw_interface_names[interface].len);
  reader += wlw_bytes_to_words (wlw_interface_names[interface].len);
  *(reader++) = *ptrs.version;
  *(reader++) = id;
  max_msg.hdr =
    wlw_make_header (registry, (char *) reader - (char *) &max_msg,
                     wl_registry_r_bind_op);
  write (wlw_sockfd, &max_msg, wlw_get_size (&max_msg.hdr));
  return id;
}

struct wl_compositor_r_create_surface
{
  struct wlw_header hdr;
  wlw_new_id id;
};

struct xdg_wm_base_r_get_xdg_surface
{
  struct wlw_header hdr;
  wlw_new_id id;
  wlw_word surface;
};

struct xdg_wm_base_e_ping
{
  wlw_word serial;
};

struct xdg_wm_base_r_pong
{
  struct wlw_header hdr;
  wlw_word serial;
};

struct xdg_surface_r_get_toplevel
{
  struct wlw_header hdr;
  wlw_new_id id;
};

struct wl_surface_r_commit
{
  struct wlw_header hdr;
};

struct xdg_surface_e_configure
{
  wlw_word serial;
};

#define xdg_toplevel_rdyn_set_title_buf(title_buf) \
struct { \
  struct wlw_header hdr; \
  wlw_stringbuf (title_buf) title; \
}

struct xdg_toplevel_e_configure
{
  wlw_word width;
  wlw_word height;
  wlw_word states_len;
  wlw_word states_arr[1];
};

struct xdg_surface_r_ack_configure
{
  struct wlw_header hdr;
  wlw_word serial;
};

struct wl_shm_e_format
{
  wlw_word format;
};

enum wl_shm_format
{
  wl_shm_format_argb8888 = 0,
  wl_shm_format_xrgb8888 = 1
};

struct wl_shm_r_create_pool
{
  struct wlw_header hdr;
  wlw_new_id id;
  /* fd shm_fd; */
  wlw_word size;
};

struct wl_shm_pool_r_resize
{
  struct wlw_header hdr;
  wlw_word size;
};

struct wl_shm_pool_r_create_buffer
{
  struct wlw_header hdr;
  wlw_new_id id;
  wlw_word offset;
  wlw_word width;
  wlw_word height;
  wlw_word stride;
  wlw_word format;
};

struct wl_surface_r_attach
{
  struct wlw_header hdr;
  wlw_word buffer;
  wlw_word x;
  wlw_word y;
};

struct wl_surface_r_damage_buffer
{
  struct wlw_header hdr;
  wlw_word x;
  wlw_word y;
  wlw_word width;
  wlw_word height;
};


struct wl_buffer_r_destroy
{
  struct wlw_header hdr;
};

struct wl_seat_r_get_keyboard
{
  struct wlw_header hdr;
  wlw_new_id id;
};

enum wl_keyboard_key_state
{
  wl_keyboard_key_state_released = 0,
  wl_keyboard_key_state_pressed = 1,
  wl_keyboard_key_state_repeated = 2
};

struct wl_keyboard_e_key
{
  wlw_word serial;
  wlw_word time;
  wlw_word key;
  wlw_word state;
};


/* not in the actual wayland spec.  it's in
   libxkbcommon/src/keymap.h */
enum wlw_keyboard_e_mod_index
{
  wlw_keyboard_e_mod_shift = 1 << 0,
  wlw_keyboard_e_mod_caps = 1 << 1,
  wlw_keyboard_e_mod_ctrl = 1 << 2,
  wlw_keyboard_e_mod_mod1 = 1 << 3,
  wlw_keyboard_e_mod_mod2 = 1 << 4,
  wlw_keyboard_e_mod_mod3 = 1 << 5,
  wlw_keyboard_e_mod_mod4 = 1 << 6,
  wlw_keyboard_e_mod_mod5 = 1 << 7,
};

struct wlw_keyboard_e_modifiers
{
  wlw_word serial;
  wlw_word mods_depressed;
  wlw_word mods_latched;
  wlw_word mods_locked;
  wlw_word group;
};

/* setup code */

static struct
{
  wlw_word compositor;
  wlw_word seat;
  wlw_word surface;
  wlw_word wm_base;
  wlw_word shm;
} wlw_state = { 0 };

static struct
{
  wlw_word pool;
  wlw_word buffer;
  wlw_word width, height;
  wlw_word pending_width, pending_height;
  int fd;
  int cap;
  uint32_t *fb;
} wlw_face = { 0,
  .pending_width = 512,
  .pending_height = 512,
};

static void
wlw_on_error (const struct wlw_untyped *msgs, int n)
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
wlw_initialise_everything (void)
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
    wlw_make_header (wlw_state.seat, sizeof (tx.keyboard),
                     wl_seat_r_get_keyboard_op);
  tx.keyboard.id = wlw_genid (wl_keyboard_i);

  tx.surface.hdr = wlw_make_header (wlw_state.compositor, sizeof (tx.surface),
                                    wl_compositor_r_create_surface_op);
  tx.surface.id = wlw_genid (wl_surface_i);
  wlw_state.surface = tx.surface.id;

  tx.xdg_surface.hdr =
    wlw_make_header (wlw_state.wm_base, sizeof (tx.xdg_surface),
                     xdg_wm_base_r_get_xdg_surface_op);
  tx.xdg_surface.id = wlw_genid (xdg_surface_i);
  tx.xdg_surface.surface = tx.surface.id;

  tx.toplevel.hdr =
    wlw_make_header (tx.xdg_surface.id, sizeof (tx.toplevel),
                     xdg_surface_r_get_toplevel_op);
  tx.toplevel.id = wlw_genid (xdg_toplevel_i);

  wlw_face.cap = wlw_face.pending_width * wlw_face.pending_height * 4;
  wlw_face.fd = memfd_create ("wl_shm", MFD_CLOEXEC);
  ftruncate (wlw_face.fd, wlw_face.cap);
  wlw_face.fb =
    mmap (NULL, wlw_face.cap, PROT_READ | PROT_WRITE, MAP_SHARED, wlw_face.fd,
          0);
  memset (wlw_face.fb, 0xFF, wlw_face.cap);     // clear

  tx.pool.hdr =
    wlw_make_header (wlw_state.shm, sizeof (tx.pool),
                     wl_shm_r_create_pool_op);
  tx.pool.id = wlw_genid (wl_shm_pool_i);
  tx.pool.size = wlw_face.cap;
  wlw_face.pool = tx.pool.id;

  tx.buffer.hdr =
    wlw_make_header (wlw_face.pool, sizeof (tx.buffer),
                     wl_shm_pool_r_create_buffer_op);
  tx.buffer.id = wlw_genid (wl_buffer_i);
  tx.buffer.offset = 0;
  tx.buffer.width = wlw_face.pending_width;
  tx.buffer.height = wlw_face.pending_height;
  tx.buffer.stride = wlw_face.pending_width * 4;
  tx.buffer.format = wl_shm_format_argb8888;
  wlw_face.buffer = tx.buffer.id;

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
    char buf[CMSG_SPACE (sizeof (wlw_face.fd))] = { 0 };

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
    cmsg->cmsg_len = CMSG_LEN (sizeof (wlw_face.fd));
    /* CMSG_DATA(cmsg) should be just (void*)(cmsg[1]),
       aka (void*)((struct cmsghdr*)buf)[1]
       aka take buf, skip the header */
    memcpy (CMSG_DATA (cmsg), &wlw_face.fd, sizeof (wlw_face.fd));

    sendmsg (wlw_sockfd, &prep, 0);
  }
}

static void
wlw_on_registry_global (const struct wlw_untyped *msgs, int n)
{
  const struct wlw_untyped *msg;
  while ((msg = wlw_iter_next (&msgs, &n)))
    {
      struct wl_registry_e_global_ptrs ptrs = wl_registry_e_global (msg);
      const char *iname = ptrs.interface->str;

      if (!wlw_state.compositor
          && !strcmp (iname, wlw_interface_names[wl_compositor_i].str))
        wlw_state.compositor =
          wl_registry_r_bind (msg->hdr.object, wl_compositor_i, ptrs);
      else if (!wlw_state.seat
               && !strcmp (iname, wlw_interface_names[wl_seat_i].str))
        wlw_state.seat =
          wl_registry_r_bind (msg->hdr.object, wl_seat_i, ptrs);
      else if (!wlw_state.wm_base
               && !strcmp (iname, wlw_interface_names[xdg_wm_base_i].str))
        wlw_state.wm_base =
          wl_registry_r_bind (msg->hdr.object, xdg_wm_base_i, ptrs);
      else if (!wlw_state.shm
               && !strcmp (iname, wlw_interface_names[wl_shm_i].str))
        wlw_state.shm = wl_registry_r_bind (msg->hdr.object, wl_shm_i, ptrs);
    }

  if (wlw_state.compositor && wlw_state.seat && wlw_state.wm_base
      && wlw_state.shm)
    wlw_initialise_everything ();
}

static void
wlw_on_toplevel_configure (const struct wlw_untyped *msgs, int n)
{
  const struct xdg_toplevel_e_configure *event =
    (const void *) &msgs[0].payload;
  assert (n == 1);
  if (event->width)
    wlw_face.pending_width = event->width;
  if (event->height)
    wlw_face.pending_height = event->height;
}

static void
wlw_resize_window (void)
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
  int new_size = wlw_face.pending_width * wlw_face.pending_height * 4;
  int needs_resize /* wrt backing buffer */  = new_size > wlw_face.cap;

  if (needs_resize)
    {
      ftruncate (wlw_face.fd, new_size);
      wlw_face.fb =
        mremap (wlw_face.fb, wlw_face.cap, new_size, MREMAP_MAYMOVE);
      wlw_face.cap = new_size;

      tx.resize.hdr =
        wlw_make_header (wlw_face.pool, sizeof (tx.resize),
                         wl_shm_pool_r_resize_op);
      tx.resize.size = wlw_face.cap;
    }

  {
    unsigned int b;
    for (b = 0; b < wlw_face.pending_width * wlw_face.pending_height; b++)
      wlw_face.fb[b] =
        0xFF00FF00 | (0xFF * b /
                      (wlw_face.pending_width * wlw_face.pending_height));
  }

  tx.destroy.hdr =
    wlw_make_header (wlw_face.buffer, sizeof (tx.destroy),
                     wl_buffer_r_destroy_op);

  tx.buffer.hdr =
    wlw_make_header (wlw_face.pool, sizeof (tx.buffer),
                     wl_shm_pool_r_create_buffer_op);
  tx.buffer.id = wlw_face.buffer;
  tx.buffer.offset = 0;
  tx.buffer.width = wlw_face.pending_width;
  tx.buffer.height = wlw_face.pending_height;
  tx.buffer.stride = wlw_face.pending_width * 4;
  tx.buffer.format = wl_shm_format_argb8888;

  tx.attach.hdr =
    wlw_make_header (wlw_state.surface, sizeof (tx.attach),
                     wl_surface_r_attach_op);
  tx.attach.buffer = wlw_face.buffer;
  tx.attach.x = 0;
  tx.attach.y = 0;

  tx.damage.hdr =
    wlw_make_header (wlw_state.surface, sizeof (tx.damage),
                     wl_surface_r_damage_buffer_op);
  tx.damage.x = 0;
  tx.damage.y = 0;
  tx.damage.width = wlw_face.pending_width;
  tx.damage.height = wlw_face.pending_height;

  tx.commit.hdr =
    wlw_make_header (wlw_state.surface, sizeof (tx.commit),
                     wl_surface_r_commit_op);

  wlw_face.width = wlw_face.pending_width;
  wlw_face.height = wlw_face.pending_height;

  if (needs_resize)
    write (wlw_sockfd, (char *) &tx, sizeof (tx));
  else
    write (wlw_sockfd, ((char *) &tx) + sizeof (tx.resize),
           sizeof (tx) - sizeof (tx.resize));
}

static void
wlw_on_configure (const struct wlw_untyped *msgs, int n)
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

  if (wlw_face.width != wlw_face.pending_width
      || wlw_face.height != wlw_face.pending_height)
    wlw_resize_window ();
}

static void
wlw_on_ping (const struct wlw_untyped *msgs, int n)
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

static void
wlw_ignore_named (const struct wlw_untyped *msgs, int n)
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
      fprintf (stderr, "%d unhandled events: %s.%d\n", n,
               wlw_interface_names[interface].str, opcode);
    }
}

static void
wlw_setup_basic_toplevel_hooks (void)
{
  wlw_register (wl_display_i, wl_display_e_error_op, wlw_on_error);
  wlw_register (wl_registry_i, wl_registry_e_global_op,
                wlw_on_registry_global);
  wlw_register (xdg_surface_i, xdg_surface_e_configure_op, wlw_on_configure);
  wlw_register (xdg_toplevel_i, xdg_toplevel_e_configure_op,
                wlw_on_toplevel_configure);
  wlw_register (xdg_wm_base_i, xdg_wm_base_e_ping_op, wlw_on_ping);
  wlw_dispatch_fallback = wlw_ignore_named;
}

static void
wlw_kickoff (void)
{
  wlw_open ();

  struct wl_display_r_get_registry msg;
  msg.hdr = wlw_make_header (1, sizeof (msg), wl_display_r_get_registry_op);
  msg.registry = wlw_genid (wl_registry_i);
  write (wlw_sockfd, &msg, sizeof (msg));
}

#endif /* _WLW_C */
