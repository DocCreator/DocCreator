#ifndef FONTFILEMANAGER_H
#define FONTFILEMANAGER_H

#include <QMap>
#include <framework_global.h>
class QXmlStreamReader;
class QXmlStreamWriter;
namespace Models {
class Character;
}
namespace Models {
class CharacterData;
}
namespace Models {
class Font;
}

namespace IOManager {
class FRAMEWORK_EXPORT FontFileManager
{
public:
  //Font Input/Output
  static Models::Font *readFont(const QString &filepath);
  static Models::Font *fontFromBinary(const QString &filepath);
  static Models::Font *fontFromXml(const QString &filepath);
  static Models::Font *fontFromDirectory(const QString &dirpath,
                                         const QMap<QString, QString> &matches);
  [[nodiscard]] static bool writeFont(const Models::Font *font,
				    const QString &filepath);
  [[nodiscard]] static bool fontToXml(const Models::Font *font,
				    const QString &filepath);
  [[nodiscard]] static bool fontToBinary(const Models::Font *font,
				    const QString &filepath);
  /*
    Set the four lines of @a character in the font file @a path (.of or
    .bof).
    @return 0 on success, -1 when the font file cannot be read, has no
    @a character, or cannot be written back.
  */
  [[nodiscard]] static int saveBaseLineInformation(const QString &path,
                                                   qreal up,
                                                   qreal base,
                                                   qreal left,
                                                   qreal right,
                                                   const QString &character);
  static bool isBOFFile(const QString &filename);

private:
  // deal with unicode

  //CharacterData Input/Output
  static Models::Character *characterFromXml(QXmlStreamReader &reader);
  static void characterToXml(const Models::Character *character,
                             QXmlStreamWriter &writer);

  //Character Input/Output
  static Models::CharacterData *characterDataFromXml(QXmlStreamReader &reader);
  static void characterDataToXml(const Models::CharacterData *charData,
                                 QXmlStreamWriter &writer);
};
} // FontFileManager

#endif // FontFileManager_H
