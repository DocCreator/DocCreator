/*
  Uses the installed framework as a program outside the tree would: its
  headers, Qt and the degradation library come with its CMake package
  (DocCreator::Framework).

  A document of one paragraph is written to XML, and read back.
*/

#include <cstdio>
#include <memory>

#include <QDir>
#include <QTemporaryDir>

#include <Degradations/Degradations.hpp>
#include <iomanager/documentfilemanager.h>
#include <models/doc/doccharacter.h>
#include <models/doc/docparagraph.h>
#include <models/doc/docstring.h>
#include <models/doc/docstyle.h>
#include <models/doc/doctextblock.h>
#include <models/doc/document.h>
#include <models/doc/page.h>

int
main()
{
  QTemporaryDir dir;
  if (!dir.isValid()) {
    std::fprintf(stderr, "no temporary directory\n");
    return 1;
  }
  const QString filename = QDir(dir.path()).filePath(QStringLiteral("document.xml"));

  {
    Doc::Document document;
    auto *style = new Doc::DocStyle(QStringLiteral("default"), QStringLiteral("someFont"));
    document.addStyle(style);
    auto *paragraph = new Doc::DocParagraph(&document);
    paragraph->changeStyle(style);
    for (const QChar &c : QStringLiteral("abc"))
      paragraph->add(new Doc::DocCharacter(QString(c), 0, &document));
    document.add(paragraph);
    if (!IOManager::DocumentFileManager::documentToXml(&document, filename)) {
      std::fprintf(stderr, "the document was not written\n");
      return 1;
    }
  }

  std::unique_ptr<Doc::Document> read(IOManager::DocumentFileManager::documentFromXml(filename));
  if (!read || read->getPages().isEmpty() ||
      read->currentPage()->getTextBlocks().isEmpty()) {
    std::fprintf(stderr, "the document was not read back\n");
    return 1;
  }
  QString text;
  for (Doc::DocParagraph *p : read->currentPage()->getTextBlocks().first()->getParagraphs())
    for (Doc::DocString *s : p->getStrings())
      for (Doc::DocCharacter *c : s->getCharacters())
        if (c->getDisplay() != QLatin1String("\n"))
          text += c->getDisplay();
  if (text != QStringLiteral("abc")) {
    std::fprintf(stderr, "the document read back holds \"%s\"\n", text.toUtf8().constData());
    return 1;
  }

  //and the degradation library, which comes with it
  const cv::Mat img(20, 30, CV_8UC3, cv::Scalar(200, 200, 200));
  const cv::Mat noisy = dc::NoiseDegradation::addGaussianNoise(
    img, 0.f, 20.f, dc::NoiseDegradation::AddNoiseType::ADD_NOISE_AS_IS, 7);
  if (noisy.size() != img.size()) {
    std::fprintf(stderr, "the degradation library failed\n");
    return 1;
  }

  std::printf("DocCreator::Framework works from an installed package\n");
  return 0;
}
