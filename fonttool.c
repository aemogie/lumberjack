#include <stdio.h>
#include <fcntl.h>
#include <assert.h>
#include <freetype/freetype.h>
#include <sys/param.h>

#include "fontconfig.h"

static unsigned char buf[FONT_CELL_SIZE * FONT_ASCII_COUNT];

int
main ()
{
  FT_Library library;
  FT_Init_FreeType (&library);

  FT_Face face;
  FT_New_Face (library, FONT_SRC, 0, &face);

  FT_Set_Pixel_Sizes (face, FONT_GLYPH_WIDTH, FONT_GLYPH_HEIGHT);
  for (unsigned char c = FONT_ASCII_START; c < FONT_ASCII_END; c++)
    {
      FT_Load_Glyph (face, FT_Get_Char_Index (face, c), FT_LOAD_DEFAULT);
      FT_Render_Glyph (face->glyph, FT_RENDER_MODE_NORMAL);
      assert (face->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_GRAY);
      assert (face->glyph->bitmap.num_grays == 0x100);
      for (unsigned int x = 0; x < face->glyph->bitmap.width; x++)
        for (unsigned int y = 0; y < face->glyph->bitmap.rows; y++)
          {
            int row_offset = FONT_BASELINE - face->glyph->bitmap_top + y;
            if (row_offset < 0 || row_offset >= FONT_CELL_HEIGHT)
              continue;
            int col_offset = face->glyph->bitmap_left + x;
            if (col_offset < 0 || col_offset >= FONT_CELL_WIDTH)
              continue;

#if defined(FONT_ROW_MAJOR) && FONT_ROW_MAJOR
            int row_start = FONT_ROW_STRIDE * row_offset;
            int in_row_offset =
              FONT_CELL_WIDTH * (c - FONT_ASCII_START) + col_offset;
            int dest = row_start + in_row_offset;
#else
            int in_glyph_offset = row_offset * FONT_CELL_WIDTH + col_offset;
            int glyph_start = FONT_CELL_SIZE * (c - FONT_ASCII_START);
            int dest = glyph_start + in_glyph_offset;
#endif

            buf[dest] =
              face->glyph->bitmap.buffer[y * face->glyph->bitmap.pitch + x];
          }
    }
  FILE *file = fopen (FONT_DEST, "wb");
#if defined(FONT_ROW_MAJOR) && FONT_ROW_MAJOR
  fprintf (file, "P5\n%d %d\n%d\n", FONT_CELL_WIDTH * FONT_ASCII_COUNT,
           FONT_CELL_HEIGHT, 0xFF);
#else
  fprintf (file, "P5\n%d %d\n%d\n", FONT_CELL_WIDTH,
           FONT_CELL_HEIGHT * FONT_ASCII_COUNT, 0xFF);
#endif
  fwrite (buf, sizeof (buf), 1, file);
}
