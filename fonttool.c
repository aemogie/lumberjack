#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <assert.h>
#include <freetype/freetype.h>
#include <sys/param.h>

#define ASCII_START 0x20
#define ASCII_END 0x7F
#define ASCII_COUNT (ASCII_END - ASCII_START)
#define FONT_WIDTH 16
#define FONT_HEIGHT 16
#define FONT_WIDTH_MAX (FONT_WIDTH / 2)
#define FONT_HEIGHT_MAX (FONT_HEIGHT + (FONT_HEIGHT / 4 * 3))
#define FONT_BASELINE (FONT_HEIGHT + (FONT_HEIGHT / 4 * 1))
#define GLYPH_SIZE (1 * FONT_WIDTH_MAX * FONT_HEIGHT_MAX)

#define ROW_MAJOR 0
#define ROW_STRIDE (FONT_WIDTH_MAX * ASCII_COUNT)

static unsigned char buf[GLYPH_SIZE * ASCII_COUNT];

int
main (int argc, const char **argv)
{
  assert (argc == 3);
  FT_Library library;
  FT_Init_FreeType (&library);

  FT_Face face;
  FT_New_Face (library, argv[1], 0, &face);

  FT_Set_Pixel_Sizes (face, FONT_WIDTH, FONT_HEIGHT);
  for (unsigned char c = ASCII_START; c < ASCII_END; c++)
    {
      FT_Load_Glyph (face, FT_Get_Char_Index (face, c), FT_LOAD_DEFAULT);
      FT_Render_Glyph (face->glyph, FT_RENDER_MODE_NORMAL);
      assert (face->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_GRAY);
      assert (face->glyph->bitmap.num_grays == 256);
      for (unsigned int x = 0; x < face->glyph->bitmap.width; x++)
        for (unsigned int y = 0; y < face->glyph->bitmap.rows; y++)
          {
            int row_offset = FONT_BASELINE - face->glyph->bitmap_top + y;
            if (row_offset < 0 || row_offset >= FONT_HEIGHT_MAX)
              continue;
            int col_offset = face->glyph->bitmap_left + x;
            if (col_offset < 0 || col_offset >= FONT_WIDTH_MAX)
              continue;

#if defined(ROW_MAJOR) && ROW_MAJOR
            int row_start = ROW_STRIDE * row_offset;
            int in_row_offset =
              FONT_WIDTH_MAX * (c - ASCII_START) + col_offset;
            int dest = row_start + in_row_offset;
#else
            int in_glyph_offset = row_offset * FONT_WIDTH_MAX + col_offset;
            int glyph_start = GLYPH_SIZE * (c - ASCII_START);
            int dest = glyph_start + in_glyph_offset;
#endif

            buf[dest] =
              face->glyph->bitmap.buffer[y * face->glyph->bitmap.pitch + x];
          }
    }
  int fd = creat (argv[2], 0666);
#if defined(ROW_MAJOR) && ROW_MAJOR
  dprintf (fd, "P5\n%d %d\n%d\n", FONT_WIDTH_MAX * ASCII_COUNT,
           FONT_HEIGHT_MAX, 0xFF);
#else
  dprintf (fd, "P5\n%d %d\n%d\n", FONT_WIDTH_MAX,
           FONT_HEIGHT_MAX * ASCII_COUNT, 0xFF);
#endif
  write (fd, buf, sizeof (buf));
}
