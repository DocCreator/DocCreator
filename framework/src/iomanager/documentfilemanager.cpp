#include "documentfilemanager.h"

#include <QDebug>
#include <QFile>
#include <QSaveFile>
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#include <QTextCodec>
#else
#include <QStringConverter>
#endif
#include <QTextStream>
#include <QXmlStreamReader>

#include "TxtDocumentSaver.hpp"
//#include <models/doc.h>
#include "documentloaderdirector.h"
#include "documentsaverdirector.h"
#include "xmldocumentloader.h"
#include "xmldocumentsaver.h"

namespace IOManager {

namespace {

  /*
    @return @a bytes decoded as @a encoding (Qt 5: a name QTextCodec knows;
    Qt 6: one QStringDecoder knows, or Latin-1), and set @a known to
    whether it is known (UTF-8 is used otherwise), @a invalid to whether
    some bytes were not valid in it (they are decoded as U+FFFD).
  */
  QString
  decodeAs(const QByteArray &bytes, const QString &encoding, bool &known,
           bool &invalid)
  {
    known = true;
    invalid = false;
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QTextCodec *codec = QTextCodec::codecForName(encoding.toLatin1());
    if (codec == nullptr) {
      known = false;
      codec = QTextCodec::codecForName("UTF-8");
    }
    QTextCodec::ConverterState state;
    const QString text = codec->toUnicode(bytes.constData(), bytes.size(), &state);
    invalid = (state.invalidChars > 0);
    return text;
#else
    //QStringDecoder only knows the Unicode encodings and Latin-1 by name
    if (encoding.compare(QLatin1String("ISO-8859-1"), Qt::CaseInsensitive) == 0 ||
        encoding.compare(QLatin1String("latin1"), Qt::CaseInsensitive) == 0) {
      return QString::fromLatin1(bytes);
    }
    //the name as a const char *: QStringDecoder has no constructor taking
    // a QString before Qt 6.5 (Ubuntu 24.04 has Qt 6.4)
    const QByteArray encodingName = encoding.toLatin1();
    QStringDecoder decoder(encodingName.constData());
    if (!decoder.isValid()) {
      known = false;
      decoder = QStringDecoder(QStringDecoder::Utf8);
    }
    const QString text = decoder.decode(bytes);
    invalid = decoder.hasError();
    return text;
#endif
  }

  /*
    @return @a bytes, the content of @a filepath, decoded with the encoding
    its XML declaration gives, UTF-8 if it gives none or one that Qt does
    not know.

    B: the file was decoded as UTF-8 whatever it declared: the accented
    characters of an ISO-8859-1 document were mangled. (The loader takes a
    QString, which QXmlStreamReader does not decode again.)

    B: bytes not valid in the encoding became U+FFFD without a word: the
    document was loaded with characters it did not have. They still are,
    but it is said.
  */
  QString
  decodeXml(const QByteArray &bytes, const QString &filepath)
  {
    QXmlStreamReader reader(bytes);
    while (!reader.atEnd() && reader.tokenType() != QXmlStreamReader::StartDocument &&
           reader.tokenType() != QXmlStreamReader::StartElement) {
      reader.readNext();
    }
    QString encoding = reader.documentEncoding().toString().trimmed();
    if (encoding.isEmpty()) {
      encoding = QStringLiteral("UTF-8");
    }
    bool known = true;
    bool invalid = false;
    const QString text = decodeAs(bytes, encoding, known, invalid);
    if (!known) {
      qWarning() << "DocumentFileManager:" << filepath << ": unknown encoding"
                 << encoding << ", read as UTF-8";
    }
    if (invalid) {
      qWarning() << "DocumentFileManager:" << filepath
                 << ": bytes not valid in" << (known ? encoding : QStringLiteral("UTF-8"))
                 << ", read as U+FFFD (the replacement character)";
    }
    return text;
  }

} //namespace
Doc::Document *
DocumentFileManager::documentFromXml(const QString &filepath)
{
  QFile file(filepath);
  if (! file.open(QIODevice::ReadOnly)) {
    qWarning() << "DocumentFileManager: unable to read" << filepath << ':'
	       << file.errorString();
    return nullptr;
  }
  const QByteArray bytes = file.readAll();
  file.close();
  const QString xmlCode = decodeXml(bytes, filepath);

  XMLDocumentLoader docLoader(xmlCode);
  DocumentLoaderDirector docLoaderDirector(&docLoader);
  docLoaderDirector.constructDocument();

  return docLoaderDirector.getDocument().release();
}

bool
DocumentFileManager::documentToXml(Doc::Document *document,
                                   const QString &filepath)
{
  XMLDocumentSaver docSaver(document);
  DocumentSaverDirector docSaverDirector(&docSaver);
  docSaverDirector.constructDocumentOutput();

  /*
    B: a character that XML cannot hold was written as display="", and the
    save reported a success: the character was lost at the next loading.
    The save fails, before the file is opened: it is left as it was.
  */
  if (docSaver.hasError()) {
    qWarning() << "DocumentFileManager: unable to write" << filepath
               << ": the document holds a character that XML cannot hold";
    return false;
  }

  QString documentOutput = docSaverDirector.getDocumentOutput();

  /*
    B: the file was truncated, then written: a full disk, a quota or a
    crash in the middle left a truncated document in place of the previous
    one. QSaveFile writes a temporary file, which replaces it on commit()
    only.
  */
  QSaveFile file(filepath);
  file.setDirectWriteFallback(true); //a directory where only the file is writable
  if (! file.open(QIODevice::WriteOnly)) {
    qWarning() << "DocumentFileManager: unable to write" << filepath << ':'
	       << file.errorString();
    return false;
  }

  QTextStream out(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
  out.setCodec(QTextCodec::codecForName("utf8"));
#else
  out.setEncoding(QStringConverter::Utf8);
#endif
  out << documentOutput;
  out.flush();

  /*
    The write itself can fail after the open succeeded (a full disk, a
    quota); the stream status and the close both have to be looked at.
  */
  const bool writeOk = (out.status() == QTextStream::Ok);
  if (! writeOk) {
    file.cancelWriting();
  }
  if (! file.commit()) {
    qWarning() << "DocumentFileManager: writing" << filepath << "failed:"
	       << file.errorString();
    return false;
  }
  return true;
}

bool
DocumentFileManager::documentToTxt(Doc::Document *document,
                                   const QString &filename)
{
  TxtDocumentSaver saver(document, filename);
  if (! saver.isOpen())
    return false;
  DocumentSaverDirector director(&saver);
  director.constructDocumentOutput();
  return saver.finish();
}

} //namespace IOManager
