#ifndef MAKEFONT_HPP
#define MAKEFONT_HPP

/*
  The making of a font of DocCreator from a font of the system, out of the
  window, for the tests (tests/MakeFont).
*/

#include <QString>

#include "Range.hpp"

class QFont;
class QFontMetrics;

namespace Models {
class Character;
}

/*
  @return the character @a c of @a font, drawn, with its lines, or nullptr
  if it has no width or no height. @a advance is set to its advance.
  The image covers the box of the advance and the bounding rectangle of the
  glyph; the left and right lines are the origin and the advance in it, and
  the base line the baseline.
*/
Models::Character *makeCharacter(const QFont &font,
                                 const QFontMetrics &fontMetrics,
                                 const QString &c,
                                 bool updateLeftRight,
                                 int &advance);

/*
  Write the characters of @a font in the ranges @a rv, as the font
  @a fontName, to @a outputFilename.
  @return the number of characters written, -1 if it could not be written.
*/
int saveCharactersFromFont(const RangeVector &rv,
                           const QFont &font,
                           const QString &fontName,
                           const QString &outputFilename,
                           bool updateLeftRight = false);

#endif /* ! MAKEFONT_HPP */
