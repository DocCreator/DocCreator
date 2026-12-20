#include <functional>
#include <limits>
#include <memory>
#include <type_traits>
#include <iostream>

#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QImage>

#include <catch2/catch_test_macros.hpp>

#include "models/font.h"
#include "models/character.h"
#include "models/characterdata.h"
#include "iomanager/fontfilemanager.h"
#include "context/fontcontext.h"
#include "Degradations/FileUtils.hpp"

#include "paths.hpp"

static
bool
checkEqual(const Models::Font *font1, const Models::Font *font2)
{
  if (font1 == font2) {
    return true;
  }
  if (font1 == nullptr || font2 == nullptr) {
    return false;
  }  
 
  if (font1->getName() != font2->getName()) {
    return false;
  }

  const Models::CharacterMap &characters1 = font1->getCharacters();
  const Models::CharacterMap &characters2 = font2->getCharacters();
  const size_t numCharacters = characters1.size();
  if (numCharacters != static_cast<size_t>(characters2.size())) {
    return false;
  }

  Models::CharacterMap::const_iterator i1 = characters1.constBegin();
  Models::CharacterMap::const_iterator i2 = characters2.constBegin();
  for ( ; i1 != characters1.constEnd() && i2 != characters2.constEnd() ; ++i1, ++i2) {

    assert(i1.key() == i2.key());
    const Models::Character *c1 = i1.value();
    const Models::Character *c2 = i2.value();

    if (c1->getCharacterValue() != c2->getCharacterValue()) {
      return false;
    }

    if (c1->getBaseLine() != c2->getBaseLine()) {
      return false;
    }
    if (c1->getUpLine() != c2->getUpLine()) {
      return false;
    }
    if (c1->getLeftLine() != c2->getLeftLine()) {
      return false;
    }
    if (c1->getRightLine() != c2->getRightLine()) {
      return false;
    }

    const Models::CharacterDataList &cl1 = c1->getAllCharacterData();
    const Models::CharacterDataList &cl2 = c2->getAllCharacterData();
    const size_t numVersions = cl1.size();
    if (numVersions != static_cast<size_t>(cl2.size())) {
      return false;
    }
    for (size_t j=0; j<numVersions; ++j) {
      const Models::CharacterData *cd1 = cl1[j];
      const Models::CharacterData *cd2 = cl2[j];
      if (cd1->getId() != cd2->getId()) {
	return false;
      }
      if (cd1->width() != cd2->width()) {
	return false;
      }
      if (cd1->height() != cd2->height()) {
	return false;
      }
      //TODO: check pixel by pixel !!!
      
    }
        
  }

  return true;
}

static
void
testSimple()
{
  //Check equality between a xml font and binary font 

  const char *fonts[] = {"JulesVerne.bof", "manto.bof", "montaigne.bof"};

  const QString tmpFilename1 = QString::fromStdString("tmp_font.of");
  const QString tmpFilename2 = QString::fromStdString("tmp_font.bof");
  
  const size_t numFonts = sizeof(fonts)/sizeof(const char *);

  for (size_t i=0; i<numFonts; ++i) {

    const std::string fontPath = dc::makePath(FONT_DATA_SRC_PATH, fonts[i]);
    const std::unique_ptr<Models::Font> font(
      IOManager::FontFileManager::fontFromBinary(QString::fromStdString(fontPath)));
    REQUIRE( font != nullptr );

    const bool writeOk1 =
      IOManager::FontFileManager::fontToXml(font.get(), tmpFilename1);
    REQUIRE( writeOk1 );

    const std::unique_ptr<Models::Font> font2(
      IOManager::FontFileManager::fontFromXml(tmpFilename1));
    REQUIRE( font2 != nullptr );
    REQUIRE( checkEqual(font.get(), font2.get()) ); //check XML I/O

    const bool writeOk2 =
      IOManager::FontFileManager::fontToBinary(font.get(), tmpFilename2);
    REQUIRE( writeOk2 );

    //B: read tmpFilename1, the XML file, again: the binary file was never
    // read back
    const std::unique_ptr<Models::Font> font3(
      IOManager::FontFileManager::fontFromBinary(tmpFilename2));
    REQUIRE( font3 != nullptr );
    REQUIRE( checkEqual(font.get(), font3.get()) ); //check binary I/O
    
  }
  
}


namespace {

  const uint32_t BOF_HEADER = ('B' << 24 | 'O' << 16 | 'F' << 8);

  /*
    Writes a .bof file whose header is valid and whose content is given by
    @a fill, and returns its path.
  */
  QString
  writeBOF(const QString &filename,
	   const std::function<void (QDataStream &)> &fill)
  {
    QFile file(filename);
    REQUIRE( file.open(QFile::WriteOnly | QFile::Truncate) );
    QDataStream out(&file);
    out << BOF_HEADER;
    out.setVersion(QDataStream::Qt_4_0);
    fill(out);
    file.close();
    return filename;
  }

} //namespace

static
void
testCorrupt()
{
  /*
    A count read from a font file used to be trusted: a 70-byte file
    announcing 0xFFFFFFFF versions made the reader allocate until the
    process was killed (it did not complete in 20s under a 2GB limit).
  */

  SECTION("a file that is not a font")
  {
    const QString filename = QStringLiteral("tmp_corrupt_notafont.bof");
    QFile file(filename);
    REQUIRE( file.open(QFile::WriteOnly | QFile::Truncate) );
    file.write("this is not a font at all", 25);
    file.close();

    REQUIRE( ! IOManager::FontFileManager::isBOFFile(filename) );
    REQUIRE( IOManager::FontFileManager::fontFromBinary(filename) == nullptr );
  }

  SECTION("a file that holds nothing but a header")
  {
    const QString filename = writeBOF(QStringLiteral("tmp_corrupt_header.bof"),
				      [](QDataStream &) {});
    REQUIRE( IOManager::FontFileManager::isBOFFile(filename) );
    REQUIRE( IOManager::FontFileManager::fontFromBinary(filename) == nullptr );
  }

  SECTION("a huge number of characters announced")
  {
    const QString filename =
      writeBOF(QStringLiteral("tmp_corrupt_numcharacters.bof"),
	       [](QDataStream &out) {
		 out << QStringLiteral("corrupt");
		 out << uint32_t(0xFFFFFFFF);
	       });
    REQUIRE( IOManager::FontFileManager::fontFromBinary(filename) == nullptr );
  }

  SECTION("a huge number of versions announced for a letter")
  {
    const QString filename =
      writeBOF(QStringLiteral("tmp_corrupt_numversions.bof"),
	       [](QDataStream &out) {
		 out << QStringLiteral("corrupt");
		 out << uint32_t(1);            //one character
		 out << QStringLiteral("a");    //its value
		 out << qreal(10) << qreal(20) << qreal(0) << qreal(10);
		 out << uint32_t(0xFFFFFFFF);   //its number of versions
	       });
    REQUIRE( IOManager::FontFileManager::fontFromBinary(filename) == nullptr );
  }

  SECTION("a file truncated in the middle of a letter")
  {
    const QString filename =
      writeBOF(QStringLiteral("tmp_corrupt_truncated.bof"),
	       [](QDataStream &out) {
		 out << QStringLiteral("corrupt");
		 out << uint32_t(4);            //four characters announced
		 out << QStringLiteral("a");
		 out << qreal(10) << qreal(20); //and then nothing
	       });
    REQUIRE( IOManager::FontFileManager::fontFromBinary(filename) == nullptr );
  }

  SECTION("the same letter twice")
  {
    //both letters are read, the second one is rejected and deleted
    //(it used to replace the first one, without the warning)
    const QString filename =
      writeBOF(QStringLiteral("tmp_corrupt_duplicate.bof"),
	       [](QDataStream &out) {
		 for (int i = 0; i < 2; ++i) {
		   if (i == 0) {
		     out << QStringLiteral("duplicate");
		     out << uint32_t(2);        //two characters
		   }
		   out << QStringLiteral("a");
		   out << qreal(10) << qreal(20) << qreal(0) << qreal(10);
		   out << uint32_t(1);          //one version
		   out << int(0);               //its id
		   //4 pixels wide for the first copy, 6 for the second
		   out << QImage(4 + 2 * i, 4, QImage::Format_ARGB32);
		 }
	       });
    Models::Font *font = IOManager::FontFileManager::fontFromBinary(filename);
    REQUIRE( font != nullptr );
    REQUIRE( font->getCharacters().size() == 1 );
    REQUIRE( font->getCharacter(QStringLiteral("a"))->getRandomCharacterData().getImage().width() == 4 );
    delete font;
  }

  SECTION("a letter whose anchors are not finite numbers")
  {
    //B: the NaN was kept, and the layout converted NaN positions to int
    const QString filename =
      writeBOF(QStringLiteral("tmp_corrupt_nan.bof"),
	       [](QDataStream &out) {
		 out << QStringLiteral("nan");
		 out << uint32_t(3);            //three characters
		 const qreal nan = std::numeric_limits<qreal>::quiet_NaN();
		 const qreal inf = std::numeric_limits<qreal>::infinity();
		 const struct { const char *s; qreal base, right; } letters[] = {
		   { "a", nan, 10 }, { "b", 20, inf }, { "c", 20, 10 } };
		 for (const auto &l : letters) {
		   out << QString::fromLatin1(l.s);
		   out << qreal(10) << l.base << qreal(0) << l.right;
		   out << uint32_t(1);          //one version
		   out << int(0);               //its id
		   out << QImage(4, 4, QImage::Format_ARGB32);
		 }
	       });
    Models::Font *font = IOManager::FontFileManager::fontFromBinary(filename);
    REQUIRE( font != nullptr );
    REQUIRE( font->getCharacter(QStringLiteral("a")) == nullptr );
    REQUIRE( font->getCharacter(QStringLiteral("b")) == nullptr );
    REQUIRE( font->getCharacter(QStringLiteral("c")) != nullptr );
    delete font;
  }

  SECTION("a null image is not a version of a letter")
  {
    //B: it was kept, and drawn or degraded as a letter
    const QString filename =
      writeBOF(QStringLiteral("tmp_corrupt_nullimage.bof"),
	       [](QDataStream &out) {
		 out << QStringLiteral("null");
		 out << uint32_t(2);            //two characters
		 out << QStringLiteral("a");    //a null image, and a 4x4 one
		 out << qreal(10) << qreal(20) << qreal(0) << qreal(10);
		 out << uint32_t(2);
		 out << int(0) << QImage();
		 out << int(1) << QImage(4, 4, QImage::Format_ARGB32);
		 out << QStringLiteral("b");    //a null image only
		 out << qreal(10) << qreal(20) << qreal(0) << qreal(10);
		 out << uint32_t(1);
		 out << int(0) << QImage();
	       });
    Models::Font *font = IOManager::FontFileManager::fontFromBinary(filename);
    REQUIRE( font != nullptr );
    const Models::Character *a = font->getCharacter(QStringLiteral("a"));
    REQUIRE( a != nullptr );
    REQUIRE( a->getCharacterDataCount() == 1 );
    REQUIRE( a->getCharacterData(0) == nullptr );
    REQUIRE( a->getCharacterData(1) != nullptr );
    REQUIRE( a->getCharacterData(1)->getImage().width() == 4 );
    REQUIRE( font->getCharacter(QStringLiteral("b")) == nullptr );
    delete font;
  }
}

TEST_CASE( "Testing IO" )
{ 

  SECTION("Testing font IO")
  {
    testSimple();
  }
  
}

TEST_CASE( "Testing a corrupt binary font file" )
{
  testCorrupt();
}

/*
  @return the path of a .of file holding one letter whose image announces
  @a width, @a height and @a format, and holds @a numValues pixel values.
*/
static
QString
writeOF(const QString &filename, int width, int height, int format, int numValues)
{
  QString data;
  for (int i = 0; i < numValues; ++i) {
    if (i != 0) {
      data += QLatin1String(",");
    }
    data += QString::number(0xff804020u);
  }

  const QString xml =
    QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		   "<font name=\"corrupt\">\n"
		   "  <letter char=\"a\">\n"
		   "    <anchor><upLine>0</upLine><baseLine>100</baseLine>"
		   "<leftLine>0</leftLine><rightLine>100</rightLine></anchor>\n"
		   "    <picture id=\"0\">\n"
		   "      <imageData>\n"
		   "        <width>%1</width>\n"
		   "        <height>%2</height>\n"
		   "        <format>%3</format>\n"
		   "        <data>%4</data>\n"
		   "      </imageData>\n"
		   "    </picture>\n"
		   "  </letter>\n"
		   "</font>\n")
      .arg(width).arg(height).arg(format).arg(data);

  QFile file(filename);
  REQUIRE( file.open(QFile::WriteOnly | QFile::Truncate) );
  file.write(xml.toUtf8());
  file.close();

  return filename;
}

TEST_CASE( "Testing a corrupt XML font file" )
{
  /*
    Everything the reader took from the file used to be used as it was. A
    file announcing more pixels than it holds aborted the process with a
    std::bad_alloc, and so did one whose width times height overflowed an
    int.
  */

  SECTION("a well formed file, as a control")
  {
    const QString filename =
      writeOF(QStringLiteral("tmp_corrupt_ok.of"), 4, 4, QImage::Format_ARGB32, 16);
    Models::Font *font = IOManager::FontFileManager::fontFromXml(filename);
    REQUIRE( font != nullptr );
    REQUIRE( font->getCharacters().size() == 1 );

    const Models::CharacterDataList &versions =
      font->getCharacters().constBegin().value()->getAllCharacterData();
    REQUIRE( versions.size() == 1 );
    const QImage img = versions.at(0)->getImage();
    REQUIRE( img.width() == 4 );
    REQUIRE( img.height() == 4 );
    REQUIRE( img.format() == QImage::Format_ARGB32 );
    delete font;
  }

  SECTION("fewer pixel values than the announced size")
  {
    //on the QImage::Format_ARGB32 path, which writes through scanLine()
    const QString filename =
      writeOF(QStringLiteral("tmp_corrupt_short.of"), 4, 4, QImage::Format_ARGB32, 3);
    REQUIRE( IOManager::FontFileManager::fontFromXml(filename) == nullptr );
  }

  SECTION("fewer pixel values than the announced size, on the setPixel path")
  {
    const QString filename =
      writeOF(QStringLiteral("tmp_corrupt_short2.of"), 4, 4,
	      QImage::Format_ARGB32_Premultiplied, 3);
    REQUIRE( IOManager::FontFileManager::fontFromXml(filename) == nullptr );
  }

  SECTION("more pixel values than the announced size")
  {
    const QString filename =
      writeOF(QStringLiteral("tmp_corrupt_long.of"), 2, 2, QImage::Format_ARGB32, 16);
    REQUIRE( IOManager::FontFileManager::fontFromXml(filename) == nullptr );
  }

  SECTION("a size whose product overflows an int")
  {
    const QString filename =
      writeOF(QStringLiteral("tmp_corrupt_overflow.of"), 65536, 65536,
	      QImage::Format_ARGB32, 4);
    REQUIRE( IOManager::FontFileManager::fontFromXml(filename) == nullptr );
  }

  SECTION("a null or negative size")
  {
    REQUIRE( IOManager::FontFileManager::fontFromXml(
	       writeOF(QStringLiteral("tmp_corrupt_zero.of"), 0, 4,
		       QImage::Format_ARGB32, 0)) == nullptr );
    REQUIRE( IOManager::FontFileManager::fontFromXml(
	       writeOF(QStringLiteral("tmp_corrupt_negative.of"), -4, 4,
		       QImage::Format_ARGB32, 16)) == nullptr );
  }

  SECTION("an image format that does not exist")
  {
    REQUIRE( IOManager::FontFileManager::fontFromXml(
	       writeOF(QStringLiteral("tmp_corrupt_format0.of"), 4, 4,
		       QImage::Format_Invalid, 16)) == nullptr );
    REQUIRE( IOManager::FontFileManager::fontFromXml(
	       writeOF(QStringLiteral("tmp_corrupt_format255.of"), 4, 4,
		       255, 16)) == nullptr );
  }

  const auto writeXml = [](const QString &filename, const QByteArray &xml) {
    QFile file(filename);
    REQUIRE( file.open(QFile::WriteOnly | QFile::Truncate) );
    file.write(xml);
    file.close();
    return filename;
  };
  const QByteArray letterB =
    "  <letter char=\"b\">\n"
    "    <anchor><upLine>0</upLine><baseLine>100</baseLine>"
    "<leftLine>0</leftLine><rightLine>100</rightLine></anchor>\n"
    "    <picture id=\"0\">\n"
    "      <imageData>\n"
    "        <width>1</width><height>1</height><format>5</format>"
    "<data>4278190335</data>\n" //opaque blue, QImage::Format_ARGB32
    "      </imageData>\n"
    "    </picture>\n"
    "  </letter>\n";

  SECTION("a picture without image data does not take the next letter")
  {
    //B: the image of a picture was read up to the next </imageData>, where
    // ever it was: the one of the letter after, which was lost
    const QString filename = writeXml(QStringLiteral("tmp_corrupt_nodata.of"),
      "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      "<font name=\"corrupt\">\n"
      "  <letter char=\"a\">\n"
      "    <picture id=\"0\"/>\n"
      "  </letter>\n"
      + letterB +
      "</font>\n");
    Models::Font *font = IOManager::FontFileManager::fontFromXml(filename);
    REQUIRE( font != nullptr );
    //a has no image, and is not in the font; b is, with its own image
    REQUIRE( font->getCharacter(QStringLiteral("a")) == nullptr );
    const Models::Character *b = font->getCharacter(QStringLiteral("b"));
    REQUIRE( b != nullptr );
    REQUIRE( b->getCharacterDataCount() == 1 );
    REQUIRE( b->getCharacterData(0)->getImage().pixel(0, 0) == 4278190335u );
    delete font;
  }

  SECTION("a truncated file is refused")
  {
    //B: the reader stopped at the error, and the letters read before it
    // made a font, silently missing the others
    const QByteArray full =
      "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      "<font name=\"truncated\">\n" + letterB +
      QByteArray(letterB).replace("char=\"b\"", "char=\"c\"") +
      "</font>\n";
    //cut in the middle of the second letter
    const QString filename = writeXml(QStringLiteral("tmp_corrupt_truncated.of"),
				      full.left(full.size() - letterB.size() / 2));
    REQUIRE( IOManager::FontFileManager::fontFromXml(filename) == nullptr );
  }

  SECTION("a letter whose anchors are not finite numbers")
  {
    //B: the NaN was kept, and the layout converted NaN positions to int
    const QString filename = writeXml(QStringLiteral("tmp_corrupt_nan.of"),
      "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      "<font name=\"nan\">\n" +
      QByteArray(letterB).replace("char=\"b\"", "char=\"a\"")
        .replace("<baseLine>100</baseLine>", "<baseLine>nan</baseLine>") +
      QByteArray(letterB).replace("char=\"b\"", "char=\"c\"")
        .replace("<rightLine>100</rightLine>", "<rightLine>inf</rightLine>") +
      letterB +
      "</font>\n");
    Models::Font *font = IOManager::FontFileManager::fontFromXml(filename);
    REQUIRE( font != nullptr );
    REQUIRE( font->getCharacter(QStringLiteral("a")) == nullptr );
    REQUIRE( font->getCharacter(QStringLiteral("c")) == nullptr );
    REQUIRE( font->getCharacter(QStringLiteral("b")) != nullptr );
    delete font;
  }
}

/*
  setCurrentFont() with a name that is not a font inserted a null font in
  the context, which getFontNames() then listed.
*/
TEST_CASE( "Testing FontContext::setCurrentFont with an unknown name" )
{
  Context::FontContext *context = Context::FontContext::instance();
  context->clear();
  Models::Font *font = IOManager::FontFileManager::readFont(
    QString::fromStdString(dc::makePath(FONT_DATA_SRC_PATH, "JulesVerne.bof")));
  REQUIRE( font != nullptr );
  const QString name = font->getName();
  context->addFont(font);
  context->setCurrentFont(name);
  REQUIRE( context->getCurrentFont() == font );

  context->setCurrentFont(QStringLiteral("NoSuchFont"));
  REQUIRE( context->getFontNames() == QStringList{ name } );
  REQUIRE( context->getFont(QStringLiteral("NoSuchFont")) == nullptr );
  REQUIRE( context->getCurrentFont() == font );

  context->clear();
}

namespace {

  //@return a font of one letter @a label, of one 2x2 image
  Models::Font *
  makeFont(const QString &label)
  {
    auto *font = new Models::Font(QStringLiteral("saved"));
    auto *ch = new Models::Character(label, 0, 100, 0, 100);
    QImage img(2, 2, QImage::Format_ARGB32);
    img.fill(qRgba(0, 0, 0, 255));
    ch->add(new Models::CharacterData(img, 0));
    font->addCharacter(ch);
    return font;
  }

  QByteArray
  readAll(const QString &filename)
  {
    QFile file(filename);
    REQUIRE( file.open(QFile::ReadOnly) );
    return file.readAll();
  }

} //namespace

/*
  The fonts were written over the previous file: an error in the middle
  left a truncated font. fontToXml() did not check the writer, and returned
  true whatever happened.
*/
TEST_CASE( "Testing the font saves keep the previous file on an error" )
{
  const QString dir = QStringLiteral("tmp_fontsave_dir");
  QDir().mkpath(dir);
  for (const QString &name : {QStringLiteral("f.of"), QStringLiteral("f.bof")}) {
    const QString filename = dir + QLatin1Char('/') + name;
    INFO( filename.toStdString() );
    {
      QFile file(filename);
      REQUIRE( file.open(QFile::WriteOnly | QFile::Truncate) );
      file.write("previous");
    }

    SECTION("a valid font replaces the file, and leaves nothing else")
    {
      std::unique_ptr<Models::Font> font(makeFont(QStringLiteral("a")));
      REQUIRE( IOManager::FontFileManager::writeFont(font.get(), filename) );
      std::unique_ptr<Models::Font> back(IOManager::FontFileManager::readFont(filename));
      REQUIRE( back != nullptr );
      REQUIRE( back->getCharacter(QStringLiteral("a")) != nullptr );
      //no temporary file left next to it
      REQUIRE( QDir(dir).entryList(QDir::Files | QDir::Hidden).size() == 1 );
    }

    if (name.endsWith(QLatin1String(".of"))) {
      SECTION("a letter XML cannot hold fails, and the file is left as it was")
      {
	std::unique_ptr<Models::Font> font(makeFont(QString(QChar(0x0001))));
	REQUIRE_FALSE( IOManager::FontFileManager::writeFont(font.get(), filename) );
	REQUIRE( readAll(filename) == QByteArray("previous") );
	REQUIRE( QDir(dir).entryList(QDir::Files | QDir::Hidden).size() == 1 );
      }
    }
    QFile::remove(filename);
  }
  QDir(dir).removeRecursively();
}

/*
  B: the lines of the font editor were written by parsing the file as XML:
  every save to a binary font failed; and only the base and right lines
  were written, rounded: the up and left ones were lost.
*/
TEST_CASE( "Testing saveBaseLineInformation in both formats" )
{
  const QString dir = QStringLiteral("tmp_fontlines_dir");
  QDir().mkpath(dir);
  for (const QString &name : {QStringLiteral("f.of"), QStringLiteral("f.bof")}) {
    const QString filename = dir + QLatin1Char('/') + name;
    INFO( filename.toStdString() );
    {
      std::unique_ptr<Models::Font> font(makeFont(QStringLiteral("a")));
      REQUIRE( IOManager::FontFileManager::writeFont(font.get(), filename) );
    }
    REQUIRE( IOManager::FontFileManager::saveBaseLineInformation(
               filename, 12.5, 87.25, -3.5, 91.75, QStringLiteral("a")) == 0 );
    std::unique_ptr<Models::Font> back(IOManager::FontFileManager::readFont(filename));
    REQUIRE( back != nullptr );
    const Models::Character *ch = back->getCharacter(QStringLiteral("a"));
    REQUIRE( ch != nullptr );
    REQUIRE( ch->getUpLine() == 12.5 );
    REQUIRE( ch->getBaseLine() == 87.25 );
    REQUIRE( ch->getLeftLine() == -3.5 );
    REQUIRE( ch->getRightLine() == 91.75 );
    REQUIRE( ch->getCharacterDataCount() == 1 );

    //a character the font does not have: an error, and the file unchanged
    const QByteArray before = readAll(filename);
    REQUIRE( IOManager::FontFileManager::saveBaseLineInformation(
               filename, 1, 2, 3, 4, QStringLiteral("b")) == -1 );
    REQUIRE( readAll(filename) == before );
    QFile::remove(filename);
  }
  REQUIRE( IOManager::FontFileManager::saveBaseLineInformation(
             dir + QStringLiteral("/missing.of"), 1, 2, 3, 4, QStringLiteral("a")) == -1 );
  QDir(dir).removeRecursively();
}

/*
  A font of the name of one already loaded replaced it, and the one
  replaced was deleted: whatever held it, or one of its characters (the
  characters drawn in a document), was left dangling. It is refused, and
  stays the caller's.
*/
TEST_CASE( "Testing FontContext::addFont with the name of a loaded font" )
{
  Context::FontContext *context = Context::FontContext::instance();
  context->clear();

  Models::Font *first = makeFont(QStringLiteral("a"));
  REQUIRE( context->addFont(first) );
  context->setCurrentFont(first->getName());
  const Models::Character *drawn = first->getCharacter(QStringLiteral("a"));
  REQUIRE( drawn != nullptr );

  std::unique_ptr<Models::Font> second(makeFont(QStringLiteral("b")));
  REQUIRE( second->getName() == first->getName() );
  REQUIRE_FALSE( context->addFont(second.get()) );

  //the font loaded first is still there, and still the current one
  REQUIRE( context->getFont(first->getName()) == first );
  REQUIRE( context->getCurrentFont() == first );
  REQUIRE( context->getNumberOfFonts() == 1 );
  REQUIRE( drawn->getCharacterValue() == QStringLiteral("a") ); //not deleted

  context->clear();
}

//they own raw pointers: a copy would delete them twice
static_assert(!std::is_copy_constructible_v<Models::Font> && !std::is_copy_assignable_v<Models::Font>);
static_assert(!std::is_copy_constructible_v<Models::Character> && !std::is_copy_assignable_v<Models::Character>);
