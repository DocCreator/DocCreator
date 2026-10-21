#ifndef FONT_UTILS_HPP
#define FONT_UTILS_HPP

#include <QString>
#include <QVector> //QString::toUcs4()

namespace Models {
class Font;
}

/*
  The virtual keyboard gives each of its buttons the code of a character
  of the font, as an int. It was the first QChar of the character: one
  above U+FFFF, two QChars, got its high surrogate, which no font has.
  It is its code point.
*/

//@return the character of code point @a codePoint
inline QString
codePointToString(int codePoint)
{
  const char32_t c = static_cast<char32_t>(codePoint);
  return QString::fromUcs4(&c, 1);
}

//@return the code point of @a s if it is a single one (one QChar, or a
// surrogate pair), -1 otherwise (a letter and a combining accent...)
inline int
stringToCodePoint(const QString &s)
{
  const auto u = s.toUcs4();
  return (u.size() == 1) ? static_cast<int>(u.at(0)) : -1;
}

extern float
getMeanCharacterHeight(const Models::Font &f);

extern float
getMedianCharacterHeight(const Models::Font &f);

extern int
getMaxCharacterHeight(const Models::Font &f);

extern int
getMaxCharacterHeightAndUnderBaseline(const Models::Font &f);

/*
  Compute the sum of the maximum part of character above the baseline
  and the maximum part of character under the baseline.
 */
extern int
getMaxCharacterHeightUnderAndAboveBaseline(const Models::Font &f);

/*
  Compute the sum of the mean of the 5 biggest parts of character above the baseline
  and the mean of the 5 biggest parts of character under the baseline.
 */
extern int
getMaxCharacterHeightUnderAndAboveBaseline5(const Models::Font &f);

/*
  Compute the mean of the 5 biggest parts of character above the baseline.
 */
extern int
getMaxCharacterHeightAboveBaseline5(const Models::Font &f);


static inline int
computeBestLineSpacing(const Models::Font &f)
{
  return getMaxCharacterHeightUnderAndAboveBaseline5(f);
}

static inline int
computeBestAboveBaselineHeight(const Models::Font &f)
{
  return getMaxCharacterHeightAboveBaseline5(f);
}



#endif /* ! FONT_UTILS_HPP */
