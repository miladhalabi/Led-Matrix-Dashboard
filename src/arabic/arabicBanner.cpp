#include "arabicBanner.h"
#include "arabicFont.h"

static const int SPACE_WIDTH = 2; // plus the gaps on both sides of it

uint8_t Banner::at(int step, int x, int width) const
{
  const int size = (int)columns.size();
  const int left = rightToLeft ? step - size : width - step; // where the picture starts on the display
  const int index = x - left;
  return index >= 0 && index < size ? columns[index] : 0;
}

Banner makeBanner(const String &text, LatinFont latin)
{
  Banner banner;
  const std::vector<VisualChar> chars = layoutText(text, banner.rightToLeft);

  std::vector<uint8_t> glyph;
  VisualChar previous = {0, FORM_ISOLATED};
  for (const VisualChar &c : chars)
  {
    glyph.clear();
    if (c.code == ' ')
    {
      glyph.resize(SPACE_WIDTH, 0);
    }
    else if (c.code < 128)
    {
      uint8_t buffer[8];
      const uint8_t width = latin(c.code, sizeof(buffer), buffer);
      glyph.assign(buffer, buffer + width);
    }
    else if (!drawArabicLetter(c, glyph))
    {
      continue;
    }
    if (!banner.columns.empty() && !areJoined(previous, c))
      banner.columns.push_back(0);
    banner.columns.insert(banner.columns.end(), glyph.begin(), glyph.end());
    previous = c;
  }
  return banner;
}
