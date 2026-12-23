/*
  DocCreatorMakeFont: the characters it draws from a font of the system,
  and the font it writes.
*/

#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>

#include <QApplication>
#include <QDir>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QTemporaryDir>
#include <QTimer>

#include "MainWindow.hpp"
#include "MakeFont.hpp"
#include "iomanager/fontfilemanager.h"
#include "models/character.h"
#include "models/characterdata.h"
#include "models/font.h"

namespace {

  /*
    @return a font of text of @a pixelSize pixels: the first of common
    families that is installed, the one of the application otherwise (which
    can be one the platform does not have, then replaced by any one, a font
    of symbols as well).
  */
  QFont
  textFont(int pixelSize)
  {
    QFont font = QApplication::font();
    for (const char *family : { "Arial", "Helvetica", "DejaVu Sans", "Liberation Sans" }) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
      const bool installed = QFontDatabase::hasFamily(QString::fromLatin1(family));
#else
      const bool installed = QFontDatabase().hasFamily(QString::fromLatin1(family));
#endif
      if (installed) {
        font = QFont(QString::fromLatin1(family));
        break;
      }
    }
    font.setPixelSize(pixelSize);
    return font;
  }

  //@return the number of pixels of @a img that are not transparent
  int
  numInked(const QImage &img)
  {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        n += (qAlpha(img.pixel(x, y)) != 0);
    return n;
  }

  //@return the number of pixels of @a c drawn with @a font, with room around
  int
  numInkedAlone(const QFont &font, const QString &c)
  {
    const QFontMetrics metrics(font);
    const int size = 4 * metrics.height();
    QImage img(size, size, QImage::Format_ARGB32);
    img.fill(qRgba(255, 255, 255, 0));
    QPainter p(&img);
    p.setFont(font);
    p.setPen(QPen(Qt::black));
    p.drawText(size / 4, size / 2, c);
    p.end();
    return numInked(img);
  }

} //namespace

TEST_CASE("makeCharacter draws the whole glyph, with the lines of the font")
{
  /*
    B: the glyphs were drawn in a box the advance wide and the line high,
    which cut what went out of it: an italic 'f' lost 28% of its ink, the
    left of a 'j'. The box covers the glyph; the left, right and base lines
    keep the spacing of the font.
  */
  const QFont font = textFont(40);
  //(the platform of Qt must have fonts: cf DOCCREATOR_TEST_GUI_ENVIRONMENT in
  //tests/CMakeLists.txt for Windows)
  INFO("font " << font.family().toStdString());
  REQUIRE(QFontMetrics(font).inFont(QLatin1Char('a')));
  QFont italic = font;
  italic.setItalic(true);
  for (const QFont &f : { font, italic }) {
    const QFontMetrics metrics(f);
    for (const QString c : { QStringLiteral("a"), QStringLiteral("f"), QStringLiteral("j"),
                             QStringLiteral("g"), QStringLiteral("W") }) {
      INFO("'" << c.toStdString() << "'" << (f.italic() ? " italic" : ""));
      int advance = 0;
      std::unique_ptr<Models::Character> ch(makeCharacter(f, metrics, c, false, advance));
      REQUIRE(ch != nullptr);
      REQUIRE(ch->getCharacterDataCount() == 1);
      const QImage img = ch->getAllCharacterData().first()->getImage();
      REQUIRE(advance > 0);
      REQUIRE(img.width() >= advance);
      //nothing cut (the old box cut 28% of an italic 'f'; 1% for the
      //antialiasing of other platforms)
      const int alone = numInkedAlone(f, c);
      INFO(numInked(img) << " pixels inked, " << alone << " alone");
      REQUIRE(std::abs(numInked(img) - alone) * 100 <= alone);
      //the origin and the advance, the baseline
      REQUIRE(0 <= ch->getLeftLine());
      REQUIRE(ch->getLeftLine() < ch->getRightLine());
      REQUIRE(ch->getRightLine() <= 100);
      const qreal advanceInPixels = (ch->getRightLine() - ch->getLeftLine()) * img.width() / 100;
      REQUIRE(std::abs(advanceInPixels - advance) < 0.01);
      const qreal ascentInPixels = ch->getBaseLine() * img.height() / 100;
      REQUIRE(ascentInPixels >= metrics.ascent() - 0.01);
    }
  }
}

TEST_CASE("saveCharactersFromFont writes the characters of its ranges")
{
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  const QFont font = textFont(24);
  //(Range(const char *) is of an hexadecimal string: 'A' is "41")
  const RangeVector letters = { Range('a', 'c'), Range("41") };

  const QString filename = QDir(dir.path()).filePath(QStringLiteral("abc.of"));
  //and a space, which is always added
  REQUIRE(saveCharactersFromFont(letters, font, QStringLiteral("abc"), filename) == 5);
  std::unique_ptr<Models::Font> written(IOManager::FontFileManager::readFont(filename));
  REQUIRE(written != nullptr);
  REQUIRE(written->getName() == QStringLiteral("abc"));
  for (const char *c : { "a", "b", "c", "A", " " }) {
    INFO(c);
    REQUIRE(written->getCharacter(QString::fromLatin1(c)) != nullptr);
  }

  //B: -1, not 0, when the file cannot be written
  REQUIRE(saveCharactersFromFont(letters, font, QStringLiteral("abc"),
                                 QDir(dir.path()).filePath(QStringLiteral("missing/abc.of"))) == -1);
}

namespace {

  struct TestMainWindow : public MainWindow
  {
    using MainWindow::m_outputFileLE;
    using MainWindow::saveCharacters;
  };

} //namespace

TEST_CASE("DocCreatorMakeFont says when the font could not be saved")
{
  //B: a failed write was said on the debug output only, and the status
  // bar said "saved 0 characters", for two seconds
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  TestMainWindow window;
  window.m_outputFileLE->setText(QDir(dir.path()).filePath(QStringLiteral("missing/font.of")));
  QStringList boxes;
  QTimer closer;
  QObject::connect(&closer, &QTimer::timeout, [&boxes] {
    if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
      boxes << box->text(); //(macOS shows no title)
      box->close();
    }
  });
  closer.start(50);
  window.saveCharacters();
  closer.stop();
  REQUIRE(boxes.size() == 1);
  REQUIRE(boxes.first().startsWith(QStringLiteral("Unable to write the font")));
}

int
main(int argc, char *argv[])
{
  QApplication app(argc, argv);

  return Catch::Session().run(argc, argv);
}
