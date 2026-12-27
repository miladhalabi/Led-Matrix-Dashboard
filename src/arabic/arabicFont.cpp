#include "arabicFont.h"

/**
 * An Arabic font 8 pixels high. The joining line is row 5 (the sixth from the top).
 *
 * A shape is drawn once and shared by the letters that differ only in their dots. Its forms stand side
 * by side: isolated, final, initial, medial. Letters that never join to the next one have only the first
 * two. '#' is a pixel; 'A' and 'B' are where the middle of the dots above or below goes.
 */
namespace
{
  struct Shape
  {
    const char *rows[8];
  };

  const Shape ALEF = {{
      "# #.",
      "# #.",
      "# #.",
      "# #.",
      "# #.",
      "# ##",
      ". ..",
      ". ..",
  }};
  const Shape ALEF_MADDA = {{
      "### ###",
      "... ...",
      ".#. .#.",
      ".#. .#.",
      ".#. .#.",
      ".#. .##",
      "... ...",
      "... ...",
  }};
  const Shape ALEF_HAMZA_ABOVE = {{
      "## ##.",
      "#. #..",
      ".. ...",
      ".# .#.",
      ".# .#.",
      ".# .##",
      ".. ...",
      ".. ...",
  }};
  const Shape ALEF_HAMZA_BELOW = {{
      ".# .#.",
      ".# .#.",
      ".# .#.",
      ".# .#.",
      ".# .##",
      ".. ...",
      "## ##.",
      "#. #..",
  }};
  const Shape BEH = {{
      "...... ...... ... ...",
      "..A... ..A... .A. .A.",
      "...... ...... ... ...",
      "#....# #...#. ..# .#.",
      "#....# #...#. ..# .#.",
      ".####. .##### ### ###",
      "...... ...... ... ...",
      "..B... ..B... .B. .B.",
  }};
  const Shape NOON = {{
      "..... ...... ... ...",
      "..A.. ..A... .A. .A.",
      "..... ...... ... ...",
      "#...# #...#. ..# .#.",
      "#...# #...#. ..# .#.",
      "#...# #...## ### ###",
      ".###. .###.. ... ...",
      "..... ...... ... ...",
  }};
  const Shape YEH = {{
      "..... ....... ... ...",
      "...A. ...A... .A. .A.",
      "...## ....... ... ...",
      "#.#.. #...##. ..# .#.",
      "#..#. #..#... ..# .#.",
      ".##.. .##..## ### ###",
      "..... ....... ... ...",
      "..B.. ...B... .B. .B.",
  }};
  const Shape HAH = {{
      ".A.. ..A.. ..A. ..A..",
      ".... ..... .... .....",
      "#### ###.. ##.. ##...",
      ".#.. .##.. ..#. ..#..",
      "#... #..#. ...# ...#.",
      "#.B. #.B## #### #####",
      "#... #.... .... .....",
      ".### .###. .B.. ..B..",
  }};
  const Shape DAL = {{
      ".A. .A..",
      "... ....",
      "##. .#..",
      "..# ..#.",
      "..# ..#.",
      "### ####",
      "... ....",
      "... ....",
  }};
  const Shape REH = {{
      "... ....",
      ".A. ..A.",
      "... ....",
      "..# ..#.",
      "..# ..#.",
      "..# ..##",
      ".#. .#..",
      "#.. #...",
  }};
  const Shape SEEN = {{
      "......... .......... ...... .......",
      "......A.. ......A... ...A.. ...A...",
      "......... .......... ...... .......",
      "....#.#.# ....#.#.#. .#.#.# .#.#.#.",
      "#...#.#.# #...#.#.#. .#.#.# .#.#.#.",
      "#...##### #...###### ###### #######",
      "#...#.... #...#..... ...... .......",
      ".###..... .###...... ...... .......",
  }};
  const Shape SAD = {{
      ".......... ........... ....... ........",
      ".......A.. .......A... ....A.. ....A...",
      ".......... ........... ....... ........",
      ".......##. .......##.. ....##. ....##..",
      "#...#.#..# #...#.#..#. .#.#..# .#.#..#.",
      "#...###### #...####### ####### ########",
      "#...#..... #...#...... ....... ........",
      ".###...... .###....... ....... ........",
  }};
  const Shape TAH = {{
      "#.... #..... .#.... .#.....",
      "#..A. #..A.. .#..A. .#..A..",
      "#.... #..... .#.... .#.....",
      "#.##. #.##.. .#.##. .#.##..",
      "##..# ##..#. .##..# .##..#.",
      "##### ###### ###### #######",
      "..... ...... ...... .......",
      "..... ...... ...... .......",
  }};
  const Shape AIN = {{
      "..A. ..A.. ..A. ..A..",
      ".... ..... .... .....",
      ".##. ..... ..## .....",
      "#... .###. .#.. .###.",
      ".##. #.#.. .#.. ..#..",
      "#... .#.## #### #####",
      "#... #.... .... .....",
      ".### .###. .... .....",
  }};
  const Shape FEH = {{
      "...... ....... .... .....",
      "....A. ....A.. ..A. ..A..",
      "...... ....... .... .....",
      "...### ...###. .### .###.",
      "#..#.# #..#.#. .#.# .#.#.",
      ".##### .###### #### #####",
      "...... ....... .... .....",
      "...... ....... .... .....",
  }};
  const Shape QAF = {{
      "...... ....... .... .....",
      "....A. ....A.. ..A. ..A..",
      "...... ....... .... .....",
      "...### ...###. .### .###.",
      "...#.# ...#.#. .#.# .#.#.",
      "#..### #..#### #### #####",
      "#....# #...#.. .... .....",
      ".####. .###... .... .....",
  }};
  const Shape KAF = {{
      "....# ....#. ...# ...#.",
      ".##.# .##.#. ..#. ..#..",
      ".#..# .#..#. .#.. .#...",
      "....# ....#. ..#. ..#..",
      "#...# #...#. ...# ...#.",
      ".#### .##### #### #####",
      "..... ...... .... .....",
      "..... ...... .... .....",
  }};
  const Shape GAF = {{
      "..#.# ..#.#. .#.# .#.#.",
      ".#.#. .#.#.. #.#. #.#..",
      "..#.. ..#... .#.. .#...",
      "...#. ...#.. ..#. ..#..",
      "#...# #...#. ...# ...#.",
      ".#### .##### #### #####",
      "..... ...... .... .....",
      "..... ...... .... .....",
  }};
  const Shape LAM = {{
      "...# ...#. .# .#.",
      "...# ...#. .# .#.",
      "...# ...#. .# .#.",
      "...# ...#. .# .#.",
      "#..# #..#. .# .#.",
      "#..# #..## ## ###",
      ".##. .##.. .. ...",
      ".... ..... .. ...",
  }};
  const Shape MEEM = {{
      "... .... .... .....",
      "... .... .... .....",
      "... .... .... .....",
      ".## .##. .... .....",
      "#.# #.#. .### .###.",
      "### #### ##.# ##.##",
      "#.. #... .### .###.",
      "#.. #... .... .....",
  }};
  const Shape HEH = {{
      ".A.. .A.. ...... .....",
      ".... .... ...... .....",
      ".#.. .#.. ...... .....",
      ".##. ##.. ..###. .###.",
      "#..# #.#. .#.#.# .#.#.",
      ".##. #### ###### #####",
      ".... .... ...... .#.#.",
      ".... .... ...... .###.",
  }};
  const Shape WAW = {{
      ".... .....",
      "..A. ..A..",
      ".... .....",
      ".### .###.",
      ".#.# .#.#.",
      ".### .####",
      "...# ...#.",
      "###. ###..",
  }};
  const Shape HAMZA = {{
      "...",
      "...",
      ".##",
      "#..",
      "###",
      "#..",
      "...",
      "...",
  }};
  const Shape TATWEEL = {{
      ".. .. .. ..",
      ".. .. .. ..",
      ".. .. .. ..",
      ".. .. .. ..",
      ".. .. .. ..",
      "## ## ## ##",
      ".. .. .. ..",
      ".. .. .. ..",
  }};
  const Shape LAM_ALEF_SHAPE = {{
      "#..# #..#.",
      "#..# #..#.",
      "#..# #..#.",
      ".#.# .#.#.",
      "..## ..##.",
      ".### .####",
      ".... .....",
      ".... .....",
  }};
  const Shape LAM_ALEF_MADDA_SHAPE = {{
      "###.# ###.#.",
      "....# ....#.",
      ".#..# .#..#.",
      "..#.# ..#.#.",
      "...## ...##.",
      "..### ..####",
      "..... ......",
      "..... ......",
  }};
  const Shape LAM_ALEF_HAMZA_ABOVE_SHAPE = {{
      "##..# ##..#.",
      "#...# #...#.",
      "....# ....#.",
      ".#..# .#..#.",
      "..#.# ..#.#.",
      "..### ..####",
      "..... ......",
      "..... ......",
  }};
  const Shape LAM_ALEF_HAMZA_BELOW_SHAPE = {{
      "#..# #..#.",
      "#..# #..#.",
      ".#.# .#.#.",
      "..## ..##.",
      ".### .####",
      ".... .....",
      "##.. ##...",
      "#... #....",
  }};

  // Arabic digits 0-9, then comma, semicolon and question mark
  const Shape DIGITS_LOW = {{
      ".. # #.# #.#.# .## ",
      ".. # ### ##### #.. ",
      ".. # #.. #.... .## ",
      "## # #.. #.... #.. ",
      "## # #.. #.... #.. ",
      ".. # #.. #.... #.. ",
      ".. # #.. #.... .## ",
      ".. . ... ..... ... ",
  }};
  const Shape DIGITS_HIGH = {{
      ".... ### #...# ..#.. ###",
      ".##. ..# #...# ..#.. #.#",
      "#..# ..# .#.#. .#.#. ###",
      "#..# ..# .#.#. .#.#. ..#",
      "#..# ..# .#.#. .#.#. ..#",
      "#..# ..# ..#.. #...# ..#",
      ".##. ..# ..#.. #...# ..#",
      ".... ... ..... ..... ...",
  }};
  const Shape PUNCTUATION = {{
      ".. .. .###.",
      ".. .. #...#",
      ".. .# #....",
      ".# #. .#...",
      "#. ## ..#..",
      "## .. .....",
      "## ## ..#..",
      ".. ## .....",
  }};

  enum Dots : uint8_t
  {
    PLAIN,
    ONE_ABOVE,
    TWO_ABOVE,
    THREE_ABOVE,
    HAMZA_ON_TOP,
    ONE_BELOW,
    TWO_BELOW,
    THREE_BELOW,
  };

  struct Letter
  {
    uint16_t code;
    const Shape *shape;
    Dots dots;
  };

  const Letter LETTERS[] = {
      {0x0621, &HAMZA, PLAIN},
      {0x0622, &ALEF_MADDA, PLAIN},
      {0x0623, &ALEF_HAMZA_ABOVE, PLAIN},
      {0x0624, &WAW, HAMZA_ON_TOP},
      {0x0625, &ALEF_HAMZA_BELOW, PLAIN},
      {0x0626, &YEH, HAMZA_ON_TOP},
      {0x0627, &ALEF, PLAIN},
      {0x0628, &BEH, ONE_BELOW},
      {0x0629, &HEH, TWO_ABOVE},
      {0x062A, &BEH, TWO_ABOVE},
      {0x062B, &BEH, THREE_ABOVE},
      {0x062C, &HAH, ONE_BELOW},
      {0x062D, &HAH, PLAIN},
      {0x062E, &HAH, ONE_ABOVE},
      {0x062F, &DAL, PLAIN},
      {0x0630, &DAL, ONE_ABOVE},
      {0x0631, &REH, PLAIN},
      {0x0632, &REH, ONE_ABOVE},
      {0x0633, &SEEN, PLAIN},
      {0x0634, &SEEN, THREE_ABOVE},
      {0x0635, &SAD, PLAIN},
      {0x0636, &SAD, ONE_ABOVE},
      {0x0637, &TAH, PLAIN},
      {0x0638, &TAH, ONE_ABOVE},
      {0x0639, &AIN, PLAIN},
      {0x063A, &AIN, ONE_ABOVE},
      {0x0640, &TATWEEL, PLAIN},
      {0x0641, &FEH, ONE_ABOVE},
      {0x0642, &QAF, TWO_ABOVE},
      {0x0643, &KAF, PLAIN},
      {0x0644, &LAM, PLAIN},
      {0x0645, &MEEM, PLAIN},
      {0x0646, &NOON, ONE_ABOVE},
      {0x0647, &HEH, PLAIN},
      {0x0648, &WAW, PLAIN},
      {0x0649, &YEH, PLAIN},
      {0x064A, &YEH, TWO_BELOW},
      {0x067E, &BEH, THREE_BELOW}, // peh
      {0x0686, &HAH, THREE_BELOW}, // tcheh
      {0x0698, &REH, THREE_ABOVE}, // jeh
      {0x06A4, &FEH, THREE_ABOVE}, // veh
      {0x06AF, &GAF, PLAIN},
      {LAM_ALEF, &LAM_ALEF_SHAPE, PLAIN},
      {LAM_ALEF_MADDA, &LAM_ALEF_MADDA_SHAPE, PLAIN},
      {LAM_ALEF_HAMZA_ABOVE, &LAM_ALEF_HAMZA_ABOVE_SHAPE, PLAIN},
      {LAM_ALEF_HAMZA_BELOW, &LAM_ALEF_HAMZA_BELOW_SHAPE, PLAIN},
  };

  // Where column `index` of a shape starts within its rows, and how wide it is
  bool findField(const Shape &shape, int index, int &start, int &width)
  {
    const char *row = shape.rows[0];
    int at = 0;
    for (; index > 0; index--)
    {
      while (row[at] && row[at] != ' ')
        at++;
      if (!row[at])
        return false;
      at++;
    }
    start = at;
    while (row[at] && row[at] != ' ')
      at++;
    width = at - start;
    return width > 0;
  }

  bool draw(const Shape &shape, int index, Dots dots, std::vector<uint8_t> &columns)
  {
    int start, width;
    if (!findField(shape, index, start, width))
      return false;

    const size_t first = columns.size();
    columns.resize(first + width, 0);
    auto pixel = [&](int x, int y)
    {
      if (x >= 0 && x < width && y >= 0 && y < 8)
        columns[first + x] |= (uint8_t)(1 << y);
    };

    for (int y = 0; y < 8; y++)
    {
      for (int x = 0; x < width; x++)
      {
        const char c = shape.rows[y][start + x];
        if (c == '#')
          pixel(x, y);
        if (c == 'B' && dots >= ONE_BELOW)
        {
          if (dots != TWO_BELOW)
            pixel(x, y);
          if (dots != ONE_BELOW)
          {
            pixel(x - 1, y);
            pixel(dots == TWO_BELOW ? x : x + 1, y);
          }
        }
        if (c == 'A')
        {
          if (dots == ONE_ABOVE)
            pixel(x, y);
          if (dots == TWO_ABOVE)
          {
            pixel(x - 1, y);
            pixel(x, y);
          }
          if (dots == THREE_ABOVE)
          {
            pixel(x - 1, y);
            pixel(x + 1, y);
            pixel(x, y - 1);
          }
          if (dots == HAMZA_ON_TOP)
          {
            pixel(x - 1, y - 1);
            pixel(x, y - 1);
            pixel(x - 1, y);
          }
        }
      }
    }
    return true;
  }
}

bool drawArabicLetter(const VisualChar &letter, std::vector<uint8_t> &columns)
{
  const uint16_t c = letter.code;
  if (c >= 0x0660 && c <= 0x0664)
    return draw(DIGITS_LOW, c - 0x0660, PLAIN, columns);
  if (c >= 0x0665 && c <= 0x0669)
    return draw(DIGITS_HIGH, c - 0x0665, PLAIN, columns);
  if (c == 0x060C || c == 0x061B || c == 0x061F)
    return draw(PUNCTUATION, c == 0x060C ? 0 : (c == 0x061B ? 1 : 2), PLAIN, columns);
  for (const Letter &known : LETTERS)
  {
    if (known.code == c)
      return draw(*known.shape, letter.form, known.dots, columns);
  }
  return false;
}
