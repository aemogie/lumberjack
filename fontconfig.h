#ifndef FONT_H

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

#ifndef FONT_SRC
#error "Font not provided"
#endif

#ifndef FONT_DEST
#define FONT_DEST "font.pgm"
#endif

#endif /* FONT_H */
