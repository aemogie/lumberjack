#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <assert.h>
#include <freetype/freetype.h>
#include <sys/param.h>

unsigned char buf[1 * 16 * 24 * (0x7F - 0x20)];

int
main (int argc, const char **argv)
{
  assert (argc == 2);
  FT_Library library;
  FT_Init_FreeType (&library);

  FT_Face face;
  FT_New_Face (library, argv[1], 0, &face);

  FT_Set_Pixel_Sizes (face, 0, 16);
  for (unsigned char c = 0x20; c < 0x7F; c++)
    {
      FT_Load_Glyph (face, FT_Get_Char_Index (face, c), FT_LOAD_DEFAULT);
      FT_Render_Glyph (face->glyph, FT_RENDER_MODE_NORMAL);
      assert (face->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_GRAY);
      assert (face->glyph->bitmap.num_grays == 256);

      for (unsigned int x = 0; x < face->glyph->bitmap.width; x++)
        for (unsigned int y = 0; y < face->glyph->bitmap.rows; y++)
          {
            int row_offset = 16 - face->glyph->bitmap_top + y;
            if (row_offset < 0 || row_offset >= 24)
              continue;
            int col_offset = face->glyph->bitmap_left + x;
            int row_length = 16 * (0x7F - 0x20);
            int row_start = row_offset * row_length;
            int col_start = 16 * (c - 0x20) + col_offset;
            buf[row_start + col_start] =
              face->glyph->bitmap.buffer[y * face->glyph->bitmap.pitch + x];
          }
    }
  printf ("num_faces: %ld\n", face->num_glyphs);
  int fd = creat ("test.pgm", 0666);
  dprintf (fd, "P5\n%d %d\n%d\n", 16 * (0x7F - 0x20), 16, 255);
  write (fd, buf, sizeof (buf));
}
