#include "arabicText.h"
#include <algorithm>
#include <string.h>

namespace
{
  const size_t MAX_CHARS = 500; // enough for a long message; keeps memory use bounded

  const uint16_t LAM = 0x0644;
  const uint16_t TATWEEL = 0x0640;
  const uint16_t NON_JOINER = 0x200C;
  const uint16_t JOINER = 0x200D;
  const uint16_t LEFT_TO_RIGHT_MARK = 0x200E;
  const uint16_t RIGHT_TO_LEFT_MARK = 0x200F;

  // ---------------------------------------------------------------- reading the text

  // The next character of UTF-8 text, moving `i` past it. Broken bytes give 0.
  uint32_t nextCodePoint(const String &text, unsigned int &i)
  {
    const uint8_t first = (uint8_t)text[i++];
    if (first < 0x80)
      return first;
    int more = 0;
    uint32_t code = 0;
    if ((first & 0xE0) == 0xC0)
    {
      more = 1;
      code = first & 0x1F;
    }
    else if ((first & 0xF0) == 0xE0)
    {
      more = 2;
      code = first & 0x0F;
    }
    else if ((first & 0xF8) == 0xF0)
    {
      more = 3;
      code = first & 0x07;
    }
    else
    {
      return 0;
    }
    for (; more > 0; more--)
    {
      if (i >= text.length() || ((uint8_t)text[i] & 0xC0) != 0x80)
        return 0;
      code = (code << 6) | ((uint8_t)text[i++] & 0x3F);
    }
    return code;
  }

  bool isVowelMark(uint32_t c) // small marks above and below the letters; there is no room for them
  {
    return (c >= 0x0610 && c <= 0x061A) || (c >= 0x064B && c <= 0x065F) || c == 0x0670 || (c >= 0x06D6 && c <= 0x06ED);
  }

  // Look-alikes of characters we can draw. 0 = leave it out.
  uint16_t simplify(uint32_t c)
  {
    if (c == '\n' || c == '\r' || c == '\t' || c == 0x00A0)
      return ' ';
    if (c < ' ' || c == 0x7F || c > 0xFFFF || isVowelMark(c))
      return 0;
    if (c < 0x7F)
      return c;
    switch (c)
    {
    case 0x2018:
    case 0x2019:
      return '\'';
    case 0x201C:
    case 0x201D:
    case 0x00AB:
    case 0x00BB:
      return '"';
    case 0x2013:
    case 0x2014:
      return '-';
    case 0x066A:
      return '%';
    case 0x066B:
      return '.';
    case 0x0671:
      return 0x0627; // alef wasla
    case 0x06A9:
      return 0x0643; // keheh -> kaf
    case 0x06CC:
      return 0x0649; // Farsi yeh -> yeh without dots
    }
    if (c >= 0x06F0 && c <= 0x06F9)
      return c - 0x06F0 + 0x0660; // Persian digits
    if (c >= 0x0600 && c <= 0x06FF)
      return c;
    if (c >= NON_JOINER && c <= RIGHT_TO_LEFT_MARK)
      return c;
    return 0;
  }

  // ---------------------------------------------------------------- joining

  enum Joining
  {
    JOINS_NOTHING,
    JOINS_BEFORE, // only to the letter before it, like alef and reh
    JOINS_BOTH,
  };

  Joining joining(uint16_t c)
  {
    switch (c)
    {
    case 0x0622: // alef and its hamza forms
    case 0x0623:
    case 0x0625:
    case 0x0627:
    case 0x0624: // waw
    case 0x0648:
    case 0x0629: // teh marbuta
    case 0x062F: // dal, thal
    case 0x0630:
    case 0x0631: // reh, zain, jeh
    case 0x0632:
    case 0x0698:
    case LAM_ALEF:
    case LAM_ALEF_MADDA:
    case LAM_ALEF_HAMZA_ABOVE:
    case LAM_ALEF_HAMZA_BELOW:
      return JOINS_BEFORE;
    case JOINER:
      return JOINS_BOTH;
    }
    if ((c >= 0x0626 && c <= 0x064A && c != 0x063B && c != 0x063C) || c == 0x067E || c == 0x0686 || c == 0x06A4 || c == 0x06AF)
      return JOINS_BOTH;
    return JOINS_NOTHING;
  }

  bool isDirectionMark(uint16_t c) { return c == LEFT_TO_RIGHT_MARK || c == RIGHT_TO_LEFT_MARK; }

  uint16_t lamAlef(uint16_t alef)
  {
    switch (alef)
    {
    case 0x0622:
      return LAM_ALEF_MADDA;
    case 0x0623:
      return LAM_ALEF_HAMZA_ABOVE;
    case 0x0625:
      return LAM_ALEF_HAMZA_BELOW;
    case 0x0627:
      return LAM_ALEF;
    }
    return 0;
  }

  std::vector<VisualChar> readAndJoin(const String &text)
  {
    std::vector<VisualChar> chars;
    for (unsigned int i = 0; i < text.length() && chars.size() < MAX_CHARS;)
    {
      const uint16_t c = simplify(nextCodePoint(text, i));
      if (c == 0)
        continue;
      const uint16_t pair = !chars.empty() && chars.back().code == LAM ? lamAlef(c) : 0;
      if (pair)
        chars.back().code = pair;
      else
        chars.push_back({c, FORM_ISOLATED});
    }

    VisualChar *previous = nullptr;
    for (VisualChar &c : chars)
    {
      if (isDirectionMark(c.code))
        continue; // invisible, and the letters around it still join
      if (previous && joining(previous->code) == JOINS_BOTH && joining(c.code) != JOINS_NOTHING)
      {
        previous->form = previous->form == FORM_FINAL ? FORM_MEDIAL : FORM_INITIAL;
        c.form = FORM_FINAL;
      }
      previous = &c;
    }

    // These two only tell which letters join
    chars.erase(std::remove_if(chars.begin(), chars.end(), [](const VisualChar &c)
                               { return c.code == NON_JOINER || c.code == JOINER; }),
                chars.end());
    return chars;
  }

  // ---------------------------------------------------------------- direction
  // The Unicode bidirectional algorithm (UAX #9) without explicit embeddings, which chat messages do not
  // need. The rule names (W2, N1, ...) are those of the standard.

  enum Direction : uint8_t
  {
    DIR_L,        // Latin letter
    DIR_R,        // right-to-left
    DIR_ARABIC,   // Arabic letter
    DIR_NUMBER,   // 0-9
    DIR_ARABIC_NUMBER,
    DIR_SIGN,     // + -
    DIR_UNIT,     // # $ %
    DIR_SEPARATOR, // , . / :
    DIR_NEUTRAL,
  };

  Direction direction(uint16_t c)
  {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == LEFT_TO_RIGHT_MARK)
      return DIR_L;
    if (c >= '0' && c <= '9')
      return DIR_NUMBER;
    if (c >= 0x0660 && c <= 0x0669)
      return DIR_ARABIC_NUMBER;
    if (c == RIGHT_TO_LEFT_MARK)
      return DIR_R;
    if (c == '+' || c == '-')
      return DIR_SIGN;
    if (c == '#' || c == '$' || c == '%')
      return DIR_UNIT;
    if (c == ',' || c == '.' || c == '/' || c == ':' || c == 0x060C)
      return DIR_SEPARATOR;
    if (c >= 0x0600)
      return DIR_ARABIC;
    return DIR_NEUTRAL;
  }

  // Rule N0: both brackets of a pair get the same direction, so they stay around their text
  void resolveBrackets(const std::vector<VisualChar> &chars, std::vector<uint8_t> &dir, uint8_t base)
  {
    static const char OPENING[] = "([{";
    static const char CLOSING[] = ")]}";
    const size_t n = chars.size();
    std::vector<size_t> open;
    std::vector<size_t> closedBy(n, 0); // for an opening bracket: where its partner is
    for (size_t i = 0; i < n; i++)
    {
      const uint16_t c = chars[i].code;
      if (dir[i] != DIR_NEUTRAL || c == 0 || c > 127)
        continue;
      if (strchr(OPENING, c))
        open.push_back(i);
      const char *closing = strchr(CLOSING, c);
      if (!closing)
        continue;
      for (size_t k = open.size(); k > 0; k--)
      {
        if (chars[open[k - 1]].code == (uint16_t)OPENING[closing - CLOSING])
        {
          closedBy[open[k - 1]] = i;
          open.resize(k - 1);
          break;
        }
      }
    }

    auto side = [&](size_t i) -> uint8_t // numbers count as right-to-left here
    { return dir[i] == DIR_NEUTRAL || dir[i] == DIR_L ? dir[i] : (uint8_t)DIR_R; };

    uint8_t before = base;
    for (size_t i = 0; i < n; i++)
    {
      if (closedBy[i])
      {
        bool same = false, opposite = false;
        for (size_t k = i + 1; k < closedBy[i]; k++)
        {
          if (side(k) != DIR_NEUTRAL)
            (side(k) == base ? same : opposite) = true;
        }
        if (same || opposite)
          dir[i] = dir[closedBy[i]] = same ? base : before;
      }
      if (side(i) != DIR_NEUTRAL)
        before = side(i);
    }
  }

  std::vector<uint8_t> levels(const std::vector<VisualChar> &chars, bool rightToLeft)
  {
    const size_t n = chars.size();
    const Direction base = rightToLeft ? DIR_R : DIR_L;
    std::vector<uint8_t> dir(n);
    for (size_t i = 0; i < n; i++)
      dir[i] = direction(chars[i].code);

    uint8_t strong = base;
    for (size_t i = 0; i < n; i++) // W2, W3
    {
      if (dir[i] == DIR_NUMBER && strong == DIR_ARABIC)
        dir[i] = DIR_ARABIC_NUMBER;
      else if (dir[i] == DIR_L || dir[i] == DIR_R || dir[i] == DIR_ARABIC)
        strong = dir[i];
      if (dir[i] == DIR_ARABIC)
        dir[i] = DIR_R;
    }
    for (size_t i = 1; i + 1 < n; i++) // W4: "3.5", "12:30"
    {
      const bool sameNumbers = dir[i - 1] == dir[i + 1];
      if (sameNumbers && dir[i - 1] == DIR_NUMBER && (dir[i] == DIR_SIGN || dir[i] == DIR_SEPARATOR))
        dir[i] = DIR_NUMBER;
      else if (sameNumbers && dir[i - 1] == DIR_ARABIC_NUMBER && dir[i] == DIR_SEPARATOR)
        dir[i] = DIR_ARABIC_NUMBER;
    }
    for (size_t i = 0; i < n;) // W5: "$5", "20%"
    {
      size_t end = i;
      while (end < n && dir[end] == DIR_UNIT)
        end++;
      if (end > i && ((i > 0 && dir[i - 1] == DIR_NUMBER) || (end < n && dir[end] == DIR_NUMBER)))
        std::fill(dir.begin() + i, dir.begin() + end, (uint8_t)DIR_NUMBER);
      i = end + 1;
    }
    strong = base;
    for (size_t i = 0; i < n; i++) // W6, W7
    {
      if (dir[i] == DIR_SIGN || dir[i] == DIR_UNIT || dir[i] == DIR_SEPARATOR)
        dir[i] = DIR_NEUTRAL;
      else if (dir[i] == DIR_L || dir[i] == DIR_R)
        strong = dir[i];
      else if (dir[i] == DIR_NUMBER && strong == DIR_L)
        dir[i] = DIR_L;
    }
    resolveBrackets(chars, dir, base);
    for (size_t i = 0; i < n;) // N1, N2: spaces and signs follow their surroundings
    {
      size_t end = i;
      while (end < n && dir[end] == DIR_NEUTRAL)
        end++;
      if (end > i)
      {
        const uint8_t before = i == 0 ? base : (dir[i - 1] == DIR_L ? DIR_L : DIR_R);
        const uint8_t after = end == n ? base : (dir[end] == DIR_L ? DIR_L : DIR_R);
        std::fill(dir.begin() + i, dir.begin() + end, before == after ? before : (uint8_t)base);
      }
      i = end + 1;
    }

    std::vector<uint8_t> level(n);
    for (size_t i = 0; i < n; i++) // I1, I2
    {
      if (dir[i] == DIR_R)
        level[i] = 1;
      else if (dir[i] == DIR_L)
        level[i] = rightToLeft ? 2 : 0;
      else
        level[i] = 2;
    }
    for (size_t i = n; i > 0 && chars[i - 1].code == ' '; i--) // L1
      level[i - 1] = rightToLeft ? 1 : 0;
    return level;
  }

  uint16_t mirrored(uint16_t c)
  {
    static const char PAIRS[] = "()[]{}<>";
    for (int i = 0; PAIRS[i]; i++)
    {
      if (c == (uint16_t)PAIRS[i])
        return PAIRS[i ^ 1];
    }
    return c;
  }
}

bool hasArabic(const String &text)
{
  for (unsigned int i = 0; i < text.length();)
  {
    const uint16_t c = simplify(nextCodePoint(text, i));
    if (c >= 0x0600 && c <= 0x06FF)
      return true;
  }
  return false;
}

std::vector<VisualChar> layoutText(const String &text, bool &rightToLeft)
{
  std::vector<VisualChar> chars = readAndJoin(text);

  rightToLeft = false;
  for (const VisualChar &c : chars)
  {
    const Direction d = direction(c.code);
    if (d == DIR_L)
      break;
    if (d == DIR_R || d == DIR_ARABIC)
    {
      rightToLeft = true;
      break;
    }
  }

  std::vector<uint8_t> level = levels(chars, rightToLeft);
  for (size_t i = 0; i < chars.size(); i++)
  {
    if (level[i] == 1)
      chars[i].code = mirrored(chars[i].code);
  }
  for (uint8_t depth = 2; depth > 0; depth--) // L2
  {
    for (size_t i = 0; i < chars.size();)
    {
      size_t end = i;
      while (end < chars.size() && level[end] >= depth)
        end++;
      std::reverse(chars.begin() + i, chars.begin() + end);
      std::reverse(level.begin() + i, level.begin() + end);
      i = end + 1;
    }
  }

  chars.erase(std::remove_if(chars.begin(), chars.end(), [](const VisualChar &c)
                             { return isDirectionMark(c.code); }),
              chars.end());
  return chars;
}

bool areJoined(const VisualChar &left, const VisualChar &right)
{
  return (left.form == FORM_FINAL || left.form == FORM_MEDIAL) && (right.form == FORM_INITIAL || right.form == FORM_MEDIAL);
}
