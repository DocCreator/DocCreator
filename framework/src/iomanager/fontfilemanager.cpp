#include "fontfilemanager.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>

#include <QDebug>
#include <QDir>
#include <QDomDocument>
#include <QFile>
#include <QSaveFile>
#include <QImage>
#include <QRgb>
#include <QStringList>
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#include <QTextCodec>
#else
#include <QStringConverter>
#endif
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "models/character.h"
#include "models/characterdata.h"
#include "models/font.h"

namespace IOManager {


Models::Font *
FontFileManager::readFont(const QString &filepath)
{
  if (isBOFFile(filepath)) {
    return fontFromBinary(filepath);
  }
  return fontFromXml(filepath);
}

bool
FontFileManager::writeFont(const Models::Font *font, const QString &filepath)
{
  if (filepath.endsWith(".of", Qt::CaseInsensitive)) {
    return fontToXml(font, filepath);
  }
  return fontToBinary(font, filepath);
}

/*
  B: the anchors of a letter were taken as they were read: a NaN or an
  infinite one ("nan" in an XML file, or any value in a binary one) made
  the layout compute NaN positions, and convert them to int: undefined
  behaviour. Such a letter is not read.
*/
static bool
hasFiniteAnchors(const Models::Character *ch)
{
  return std::isfinite(ch->getUpLine()) && std::isfinite(ch->getBaseLine()) &&
         std::isfinite(ch->getLeftLine()) && std::isfinite(ch->getRightLine());
}

Models::Font *
FontFileManager::fontFromXml(const QString &filepath)
{
  //B:TODO:UGLY: errors are not checked correctly ! What if file is corrupt ?

  //qDebug()<<"FontFileManager::fontFromXml("<<filepath<<")";

  QFile file(filepath);
  const bool ok = file.open(QFile::ReadOnly);
  if (!ok) {
    std::cerr << "Warning: unable to open input font file: " << filepath.toStdString()
              << "\n";
    return nullptr;
  }

  auto font = new Models::Font();

  QXmlStreamReader reader(&file);

  //Reading font from xml
  while (!reader.atEnd()) {
    if (reader.name() == QLatin1String("font") &&
        reader.tokenType() == QXmlStreamReader::StartElement) {
      font->setName(
        reader.attributes().value(QStringLiteral("name")).toString());

      while (!(reader.tokenType() == QXmlStreamReader::EndElement &&
               reader.name() == QLatin1String("font")) &&
             !reader.atEnd()) {
        QXmlStreamReader::TokenType token = reader.readNext();
        if (reader.name() == QLatin1String("letter") &&
            token == QXmlStreamReader::StartElement) {
          const QString s =
            reader.attributes().value(QStringLiteral("char")).toString();

          Models::Character *ch = characterFromXml(reader);
          ch->setCharacterValue(s);
          if (!hasFiniteAnchors(ch)) {
            std::cerr << "Warning: letter \"" << s.toStdString()
                      << "\" has an anchor that is not a finite number in font file: "
                      << filepath.toStdString() << "\n";
            delete ch;
          } else if (ch->getCharacterDataCount() == 0) {
            std::cerr << "Warning: No picture found for letter \""
                      << s.toStdString()
                      << "\"\n in font file: " << filepath.toStdString()
                      << "\n";
            delete ch;
          } else {
            //B: addCharacter() replaces a letter already in the font, and
            // returned true: this warning never came, and the last copy of
            // a duplicated letter won. The first one is kept now.
            const bool addOk = (font->getCharacter(s) == nullptr) &&
                               font->addCharacter(ch);
            if (!addOk) {
              std::cerr << "Warning: letter \"" << s.toStdString()
                        << "\" is present several times in font file: "
                        << filepath.toStdString() << "\n";
              delete ch; //B: not added, thus not owned by the font
            }
          }
        }
      }
    }
    reader.readNext();
  }
  //reading from xml finished

  file.close();

  //B: an error (a truncated or malformed file) stopped the reading, and the
  // letters read before it made a font, silently missing the others
  if (reader.hasError()) {
    std::cerr << "Error: invalid font file: " << filepath.toStdString()
              << ": " << reader.errorString().toStdString() << " (line "
              << reader.lineNumber() << ")\n";
    delete font;
    return nullptr;
  }

  if (font->getCharacters().empty()) {
    delete font;
    return nullptr;
  }

  return font;
}

Models::Font *
FontFileManager::fontFromDirectory(const QString &dirpath,
                                   const QMap<QString, QString> &matches)
{
  qDebug() << "importing font ........";
  QDir dir(dirpath);
  QString fontName = dir.dirName();
  auto font = new Models::Font(fontName);
  QStringList fileList = dir.entryList();

  for (const QString &filename : fileList) {

    //TODO: check Qt supported image formats
    if (filename.endsWith(QStringLiteral(".jpg")) ||
        filename.endsWith(QStringLiteral(".png")) ||
        filename.endsWith(QStringLiteral(".JPG")) ||
        filename.endsWith(QStringLiteral(".PNG")) ||
        filename.endsWith(QStringLiteral(".bmp")) ||
        filename.endsWith(QStringLiteral(
          ".BMP"))) //B:TODO:UGLY: check image formats supported by Qt
    {
      // format : fontname_U+code_order.*
      const int firstUnderscoreIndex = filename.indexOf('_');
      const int secondUnderscoreIndex =
        filename.indexOf('_', firstUnderscoreIndex + 1);
      const int dotExtensionIndex =
        filename.indexOf('.', secondUnderscoreIndex + 1);

      QString character =
        filename.mid(firstUnderscoreIndex + 1,
                     secondUnderscoreIndex - firstUnderscoreIndex - 1);
      if (character == QStringLiteral("[pasdecode]"))
        continue;

      // deal with unicode - 16 bit
      const int plusSeparationFirstIndex = character.indexOf('+');
      const int plusSeparationLastIndex = character.lastIndexOf('+');

      if (plusSeparationFirstIndex >= 0) { // style encoding
        if (plusSeparationFirstIndex !=
            plusSeparationLastIndex) { // combined character
          continue;
        } else { // single character
          QString code_style = character.mid(0, plusSeparationFirstIndex);
          if (code_style.toLower() == QStringLiteral("u")) { // Unicode style
            QString code =
              character.mid(plusSeparationFirstIndex + 1, character.size());
            if (code.length() == 4) { // Unicode style-16 bit

              unsigned long ucs2 =
                strtoul(code.toStdString().c_str(), nullptr, 16);
              QChar qchar = QChar((int)ucs2);
              character = QString(qchar);
              if (character == QLatin1String(""))
                continue; // unknown character.
              qDebug() << "\t char = " << character << " code= " << code;
            } else
              continue;
          } else
            continue;
        }
      } else { // style character ascii
      }

      if (matches.contains(character))
        character = matches.value(character);

      const QString id =
        filename.mid(secondUnderscoreIndex + 1,
                     dotExtensionIndex - secondUnderscoreIndex - 1);

      QImage image(dir.absoluteFilePath(filename));
      Models::CharacterData *charData;

      if (image.format() != QImage::Format_ARGB32) {
        image = image.convertToFormat(QImage::Format_ARGB32);

        const int w = image.width();
        const int h = image.height();

        for (int y = 0; y < h; ++y) {
          QRgb *d = (QRgb *)image.scanLine(y);
          for (int x = 0; x < w; ++x) {
            const QRgb rgb = d[x];
            d[x] = qRgba(qRed(rgb),
                         qGreen(rgb),
                         qBlue(rgb),
                         255 - qGray(rgb)); //B??? why ???
          }
        }
      }
      charData = new Models::CharacterData(image, id.toInt());

      font->addCharacter(character, charData);
    }
  }

  return font;
}

bool
FontFileManager::fontToXml(const Models::Font *font, const QString &filepath)
{
  assert(font);

  /*
    B: the file was truncated, then written: an error left a truncated
    font. QSaveFile replaces it on commit() only. And nothing was checked:
    a character XML cannot hold was left out, an error of the disk
    ignored, and true returned whatever happened.
  */
  QSaveFile file(filepath);
  file.setDirectWriteFallback(true); //a directory where only the file is writable
  const bool ok = file.open(QIODevice::WriteOnly);
  if (!ok) {
    std::cerr << "Warning: unable to open output font file: " << filepath.toStdString()
              << "\n";
    return false;
  }

  QXmlStreamWriter writer;
  writer.setAutoFormatting(true);
  writer.setAutoFormattingIndent(2);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
  writer.setCodec(QTextCodec::codecForName("utf8"));
#endif
  writer.setDevice(&file);

  writer.writeStartDocument();

  writer.writeStartElement(QStringLiteral("font"));
  writer.writeAttribute(QStringLiteral("name"), font->getName());

  for (Models::Character *ch : font->getCharacters())
    characterToXml(ch, writer);

  writer.writeEndElement();

  writer.writeEndDocument();

  if (writer.hasError()) {
    file.cancelWriting();
    std::cerr << "Error: unable to write font file: " << filepath.toStdString()
              << " (a character that XML cannot hold, or an error of the disk)\n";
  }
  if (! file.commit()) {
    return false;
  }

  return true;
}

/*      PRIVATE METHODS      */
Models::Character *
FontFileManager::characterFromXml(QXmlStreamReader &reader)
{
  auto ch = new Models::Character();

  while (!(reader.tokenType() == QXmlStreamReader::EndElement &&
           reader.name() == QLatin1String("letter")) &&
         !reader.atEnd()) {
    QXmlStreamReader::TokenType tokenMain = reader.readNext();

    if (reader.name() == QLatin1String("anchor") &&
        tokenMain == QXmlStreamReader::StartElement) {
      // GETTING ANCHORS (upLine, baseLine, leftLine, and rightLine)
      //int upLine, baseLine, leftLine, rightLine;

      reader.readNext();
      while (!(reader.tokenType() == QXmlStreamReader::EndElement &&
               reader.name() == QLatin1String("anchor")) &&
             !reader.atEnd()) {
        QXmlStreamReader::TokenType token = reader.readNext();
        if (token == QXmlStreamReader::StartElement) {
          if (reader.name() == QLatin1String("upLine")) {
            reader.readNext();
            ch->setUpLine(reader.text().toString().toDouble());
          }
          if (reader.name() == QLatin1String("baseLine")) {
            reader.readNext();
            ch->setBaseLine(reader.text().toString().toDouble());
          }
          if (reader.name() == QLatin1String("leftLine")) {
            reader.readNext();
            ch->setLeftLine(reader.text().toString().toDouble());
          }
          if (reader.name() == QLatin1String("rightLine")) {
            reader.readNext();
            ch->setRightLine(reader.text().toString().toDouble());
          }
        }
      }
    }
    if (reader.name() == QLatin1String("picture") &&
        tokenMain == QXmlStreamReader::StartElement) {
      Models::CharacterData *charData = characterDataFromXml(reader);
      //B: null for a corrupt image; Character::add() stored it and every
      // user of the list dereferenced it.
      if (charData != nullptr) {
	ch->add(charData);
      }
    }
  }
  return ch;
}

void
FontFileManager::characterToXml(const Models::Character *character,
                                QXmlStreamWriter &writer)
{
  writer.writeStartElement(QStringLiteral("letter"));
  writer.writeAttribute(QStringLiteral("char"), character->getCharacterValue());

  writer.writeStartElement(QStringLiteral("anchor"));
  writer.writeTextElement(QStringLiteral("upLine"),
                          QString::number(character->getUpLine()));
  writer.writeTextElement(QStringLiteral("baseLine"),
                          QString::number(character->getBaseLine()));
  writer.writeTextElement(QStringLiteral("leftLine"),
                          QString::number(character->getLeftLine()));
  writer.writeTextElement(QStringLiteral("rightLine"),
                          QString::number(character->getRightLine()));
  writer.writeEndElement();
  for (Models::CharacterData *charData : character->getAllCharacterData()) {
    characterDataToXml(charData, writer);
  }
  writer.writeEndElement();
}

//TODO: better handling of errors. For now, we return -1 on error
int
FontFileManager::saveBaseLineInformation(const QString &path,
                                         qreal base,
                                         qreal right,
                                         const QString &character)
{
  QDomDocument doc(QStringLiteral("fontDocument"));
  QFile file(path);

  if (!file.open(QIODevice::ReadOnly)) {
    std::cerr << "Unable to load font: " << path.toStdString() << std::endl;
    return -1;
  }
  // Parse file
  if (!doc.setContent(&file)) {
    std::cerr << "Unable to parse font:" << path.toStdString() << std::endl;
    file.close();
    return -1;
  }
  file.close();
  //QDomElement docElem = doc.documentElement(); //B:unused
  QDomElement write_elem = doc.createElement(QStringLiteral("information")); //B:unused

  QDomNodeList letters = doc.elementsByTagName(QStringLiteral("letter"));

  if (letters.size() < 1) {
    //       std::cout << "Cannot find letter" << endl;
    return -1;
  }

  for (int i = 0; i < letters.size(); ++i) {
    if (letters.at(i).toElement().attribute(QStringLiteral("char"),
                                            QLatin1String("")) == character) {
      //change the baseline value
      //std::cout << "avant" << letters.at(i).firstChildElement("anchor").elementsByTagName("baseLine").at(0).firstChild().nodeValue().toStdString()  << std::endl;
      letters.at(i)
        .firstChildElement(QStringLiteral("anchor"))
        .elementsByTagName(QStringLiteral("baseLine"))
        .at(0)
        .firstChild()
        .setNodeValue(QString::number(base, 'd', 0));
      letters.at(i)
        .firstChildElement(QStringLiteral("anchor"))
        .elementsByTagName(QStringLiteral("rightLine"))
        .at(0)
        .firstChild()
        .setNodeValue(QString::number(right, 'd', 0));
      // std::cout << "aprs" <<
      // letters.at(i).firstChildElement("anchor").elementsByTagName("baseLine").at(0).firstChild().nodeValue().toStdString()
      // << std::endl;
    }
  }

  //B: the font was truncated, then written: an error left it truncated.
  // QSaveFile replaces it on commit() only.
  QSaveFile outFile(path);
  outFile.setDirectWriteFallback(true); //a directory where only the file is writable
  if (!outFile.open(QIODevice::WriteOnly)) {
    std::cerr << "Unable to re-open font XML file: " << path.toStdString()
              << std::endl;
    return -1;
  }

  const QByteArray xml = doc.toByteArray();
  if (outFile.write(xml) != xml.size()) {
    outFile.cancelWriting();
  }
  if (!outFile.commit()) {
    std::cerr << "Unable to write font XML file: " << path.toStdString()
              << std::endl;
    return -1;
  }

  return 0;
}

//int idx = 0;
Models::CharacterData *
FontFileManager::characterDataFromXml(QXmlStreamReader &reader)
{
  //GETTING CHAR IMAGE DATA
  int imgWidth = 0, imgHeight = 0, format = 0;
  QString pixelsData;

  //Get the id
  const int id =
    reader.attributes().value(QStringLiteral("id")).toString().toInt();

  /*
    B: the image was read up to the next </imageData>, wherever it was: for
    a <picture> without <imageData>, the one of the letter after, which was
    lost. The reading stops at the end of the picture too.
  */
  while (!(reader.tokenType() == QXmlStreamReader::EndElement &&
           (reader.name() == QLatin1String("imageData") ||
            reader.name() == QLatin1String("picture"))) &&
         !reader.atEnd()) {
    QXmlStreamReader::TokenType token = reader.readNext();
    if (token == QXmlStreamReader::StartElement) {
      if (reader.name() == QLatin1String("width")) {
        reader.readNext();
        imgWidth = reader.text().toString().toInt();
      }
      if (reader.name() == QLatin1String("height")) {
        reader.readNext();
        imgHeight = reader.text().toString().toInt();
      }
      if (reader.name() == QLatin1String("format")) {
        reader.readNext();
        format = reader.text().toString().toInt();
      }
      if (reader.name() == QLatin1String("data")) {
        reader.readNext();
        pixelsData = reader.text().toString();
      }
    }
  }

  /*
    B: the three values below come from the file and were used as they
    were. The dimensions were only warned about, the format was cast to a
    QImage::Format without a test, and the number of values was merely
    asserted, so it was not checked at all in a release build and the
    iterator below ran past the end of the list: a file announcing 4x4
    pixels and holding 3 values aborted the process. A font is a file one
    receives, like the .bof files fontFromBinary() reads.
  */
  if (imgWidth <= 0 || imgHeight <= 0) {
    std::cerr << "Error: corrupt font file (a character image announces "
	      << imgWidth << "x" << imgHeight << " pixels)\n";
    return nullptr;
  }

  if (format <= QImage::Format_Invalid || format >= QImage::NImageFormats) {
    std::cerr << "Error: corrupt font file (a character image announces the "
		 "image format "
	      << format << ")\n";
    return nullptr;
  }

  //B:TODO:OPTIM: who thought it would be a good idea to save images in ASCII format ???...
  // We should save a binary blob, or even better, a compressed png image...

  const QStringList pixels = pixelsData.split(QStringLiteral(","));

  //the product is computed in qint64: 65536x65536 overflows an int to 0
  if (static_cast<qint64>(imgWidth) * imgHeight != pixels.size()) {
    std::cerr << "Error: corrupt font file (a character image announces "
	      << imgWidth << "x" << imgHeight << " pixels and holds "
	      << pixels.size() << ")\n";
    return nullptr;
  }

  //building QImage
  QImage img(imgWidth, imgHeight, static_cast<QImage::Format>(format));
  if (img.isNull()) {
    std::cerr << "Error: unable to allocate a " << imgWidth << "x" << imgHeight
	      << " character image\n";
    return nullptr;
  }

  QStringList::const_iterator it = pixels.constBegin();

  if (img.format() == QImage::Format_ARGB32) {
    for (int y = 0; y < imgHeight; ++y) {
      QRgb *d = (QRgb *)img.scanLine(y);
      for (int x = 0; x < imgWidth; ++x) {
        d[x] = it->toUInt(); //B: conversion from QString to UInt !
        ++it;
      }
    }
  } else {
    for (int y = 0; y < imgHeight; ++y) {
      for (int x = 0; x < imgWidth; ++x) {
        //img.setPixel(x, y, pixels.at(y*imgWidth+x).toUInt()); //B: conversion from QString to UInt !

        img.setPixel(x, y, it->toUInt()); //B: conversion from QString to UInt !
        ++it;
      }
    }
  }

  //    QString
  //    name_idx("/home/kvcuong/AncientDocumentCreator/trunk/documentImageCreator/ImageOfFonts/letter_");
  //    name_idx.append(QString::number(idx)); name_idx.append(".png"); idx++;
  //    img->save(name_idx);

  return new Models::CharacterData(img, id);
}

void
FontFileManager::characterDataToXml(const Models::CharacterData *charData,
                                    QXmlStreamWriter &writer)
{
  writer.writeStartElement(QStringLiteral("picture"));
  writer.writeAttribute(QStringLiteral("id"),
                        QString::number(charData->getId()));
  writer.writeStartElement(QStringLiteral("imageData"));
  writer.writeTextElement(QStringLiteral("width"),
                          QString::number(charData->getImage().width()));
  writer.writeTextElement(QStringLiteral("height"),
                          QString::number(charData->getImage().height()));
  writer.writeTextElement(QStringLiteral("format"),
                          QString::number(charData->getImage().format()));
  writer.writeStartElement(QStringLiteral("data"));

  //B:TODO:OPTIM: storing each pixel as a QString is not clever.
  //B:TODO:OPTIM: could we directly write the "joined" QString ?
  //B:TODO:OPTIM: do not access image with pixel() !
  QStringList pixelData;
  const int h = charData->getImage().height();
  const int w = charData->getImage().width();
  pixelData.reserve(w * h);
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      pixelData << QString::number(charData->getImage().pixel(x, y));
    }
  }
  writer.writeCharacters(pixelData.join(QStringLiteral(",")));

  writer.writeEndElement();
  writer.writeEndElement();
  writer.writeEndElement();
}

const int HEADER = ('B' << 24 | 'O' << 16 | 'F' << 8);
const int HEADER_MASK = 0xFFFFFF00;

bool
FontFileManager::isBOFFile(const QString &filename)
{
  QFile file(filename);
  if (! file.open(QIODevice::ReadOnly)) {
    std::cerr<<"ERROR: unable to open: "<<filename.toStdString()<<"\n";
    return false;
  }

  QDataStream in(&file);
  uint32_t h = 0;
  in >> h;
  if (in.status() != QDataStream::Ok) {
    return false;
  }

  if ((h & HEADER_MASK) != HEADER) {
    return false;
  }
  return true;
}


bool
FontFileManager::fontToBinary(const Models::Font *font, const QString &filepath)
{
  assert(font);

  //B: the file was truncated, then written, and its closing not checked:
  // an error left a truncated font. QSaveFile replaces it on commit() only;
  // a return before is a cancel.
  QSaveFile file(filepath);
  file.setDirectWriteFallback(true); //a directory where only the file is writable

  if (! file.open(QIODevice::WriteOnly)) {
    std::cerr<<"Error: unable to open output font file: "<<filepath.toStdString()<<"\n";
    return false;
  }

  QDataStream out(&file);

  const uint32_t header = HEADER;
  out << header;
  if (out.status() != QDataStream::Ok)
    return false;

  out.setVersion(QDataStream::Qt_4_0);

  out << font->getName();

  const Models::CharacterMap &characters = font->getCharacters();
  const uint32_t numCharacters = characters.size();
  out << numCharacters;
  for (Models::Character *ch : characters) {
    out<<ch->getCharacterValue();
    out<<ch->getUpLine()<<ch->getBaseLine()<<ch->getLeftLine()<<ch->getRightLine();
    const Models::CharacterDataList &cD = ch->getAllCharacterData();
    const uint32_t numVersions = cD.size();
    out << numVersions;
    for (Models::CharacterData *charData : cD) {
      out<<charData->getId();
      out<<charData->getImage();
    }

  }

  if (out.status() != QDataStream::Ok)
    return false;

  if (! file.commit()) {
    std::cerr<<"Error: unable to write font file: "<<filepath.toStdString()<<"\n";
    return false;
  }

  return true;
}

Models::Font *
FontFileManager::fontFromBinary(const QString &filepath)
{
  QFile file(filepath);

  if (! file.open(QFile::ReadOnly)) {
    std::cerr<<"Error: unable to open input font file: "<<filepath.toStdString()<<"\n";
    return nullptr;
  }

  QDataStream in(&file);

  uint32_t header = 0;
  in >> header;
  if (in.status() != QDataStream::Ok)
    return nullptr;
  if ((header & HEADER_MASK) != HEADER) {
    return nullptr;
  }

  in.setVersion(QDataStream::Qt_4_0);

  QString fontName;
  in >> fontName;

  uint32_t numCharacters = 0;
  in >> numCharacters;

  if (in.status() != QDataStream::Ok || numCharacters == 0) {
    return nullptr;
  }

  /*
    B: a count read from the file must be checked against the file itself:
    "numVersions = 0xFFFFFFFF" used to make the loop below allocate four
    billion CharacterData until the process ran out of memory. Each record
    holds at least its own fields, so there cannot be more records than bytes
    left in the file.
  */
  if (static_cast<qint64>(numCharacters) > file.size() - file.pos()) {
    std::cerr << "Error: corrupt font file (it announces " << numCharacters
	      << " characters): " << filepath.toStdString() << "\n";
    return nullptr;
  }

  auto font = new Models::Font();
  font->setName(fontName);

  for (uint32_t i=0; i<numCharacters; ++i) {
    QString s;
    in >> s;
    qreal upLine, baseLine, leftLine, rightLine;
    in >> upLine >> baseLine >> leftLine >> rightLine;
    if (in.status() != QDataStream::Ok)
      break;
    auto ch = new Models::Character();
    ch->setCharacterValue(s);
    ch->setUpLine(upLine);
    ch->setBaseLine(baseLine);
    ch->setLeftLine(leftLine);
    ch->setRightLine(rightLine);
    uint32_t numVersions = 0;
    in >> numVersions;
    if (in.status() != QDataStream::Ok ||
	static_cast<qint64>(numVersions) > file.size() - file.pos()) {
      std::cerr << "Warning: corrupt font file (letter \"" << s.toStdString()
		<< "\" announces " << numVersions
		<< " versions): " << filepath.toStdString() << "\n";
      delete ch;
      break;
    }

    for (uint32_t j=0; j<numVersions; ++j) {
      int id = 0; //B: left untouched by a failed read, and then used
      in >> id;
      QImage img;
      in >> img;
      if (in.status() != QDataStream::Ok) {
	break;
      }
      //B: a null image (a QImage written null, or one QDataStream could
      // not read) was kept, and drawn or degraded as a letter
      if (img.isNull()) {
	continue;
      }
      Models::CharacterData *charData = new Models::CharacterData(img, id);
      ch->add(charData);
    }

    if (!hasFiniteAnchors(ch)) {
      std::cerr << "Warning: letter \"" << s.toStdString()
		<< "\" has an anchor that is not a finite number in font file: "
		<< filepath.toStdString() << "\n";
      delete ch;
    }
    else if (ch->getCharacterDataCount() == 0) {
      std::cerr << "Warning: No picture found for letter \""
		<< s.toStdString()
		<< "\"\n in font file: " << filepath.toStdString()
		<< "\n";
      delete ch;
    }
    else {
      //B: as in fontFromXml(): the first copy of a duplicated letter is kept
      const bool addOk = (font->getCharacter(s) == nullptr) &&
			 font->addCharacter(ch);
      if (!addOk) {
	std::cerr << "Warning: letter \"" << s.toStdString()
		  << "\" is present several times in font file: "
		  << filepath.toStdString() << "\n";
	delete ch; //B: not added, thus not owned by the font
      }
    }

  }

  if (font->getCharacters().empty()) {
    //B: as fontFromXml() does. A corrupt file used to give an empty font,
    // which every caller then used as if it held characters.
    std::cerr << "Error: no letter read from font file: "
	      << filepath.toStdString() << "\n";
    delete font;
    return nullptr;
  }

  return font;
}


} //namespace IOManager
