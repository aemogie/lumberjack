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
#define FONT_HEIGHT_MAX (FONT_HEIGHT + (FONT_HEIGHT / 2))
static unsigned char buf[1 * FONT_WIDTH * FONT_HEIGHT_MAX * ASCII_COUNT];

int
main (int argc, const char **argv)
{
  assert (argc == 2);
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
            int row_offset = FONT_HEIGHT - face->glyph->bitmap_top + y;
            if (row_offset < 0 || row_offset >= FONT_HEIGHT_MAX)
              continue;
            int col_offset = face->glyph->bitmap_left + x;
            int row_stride = FONT_WIDTH * ASCII_COUNT;
            int row_start = row_offset * row_stride;
            int col_start = FONT_WIDTH * (c - ASCII_START) + col_offset;
            buf[row_start + col_start] =
              face->glyph->bitmap.buffer[y * face->glyph->bitmap.pitch + x];
          }
    }
  int fd = creat ("test.pgm", 0666);
  dprintf (fd, "P5\n%d %d\n%d\n", FONT_WIDTH * ASCII_COUNT, FONT_HEIGHT_MAX,
           0xFF);
  write (fd, buf, sizeof (buf));
}
