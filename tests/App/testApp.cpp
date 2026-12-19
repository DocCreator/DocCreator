/*
  Tests of the DocCreator application (the DocCreatorApp library), run
  with the offscreen platform.
*/

#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "Degradations/BlurFilterDialog.hpp"
#include "Degradations/HoleDegradationDialog.hpp"
#include "Degradations/HoleDegradationQ.hpp"
#include "FontEditor/FontEditorController.hpp"
#include "FontEditor/FontEditorView.hpp"
#include "Utils/RandomElement.hpp"
#include "appconstants.h"
#include "context/fontcontext.h"
#include "core/configurationmanager.h"
#include "models/character.h"
#include "models/characterdata.h"

namespace {

  void
  writeFile(const QString &path, const QByteArray &content)
  {
    QFile file(path);
    REQUIRE(file.open(QFile::WriteOnly | QFile::Truncate));
    file.write(content);
  }

  QImage
  makeImage(int w, int h)
  {
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(Qt::white);
    for (int y = h / 4; y < h / 2; ++y) {
      for (int x = w / 4; x < w / 2; ++x) {
        img.setPixel(x, y, qRgb(0, 0, 0));
      }
    }
    return img;
  }

} //namespace

TEST_CASE("RandomElement::randomInt with an empty range")
{
  //B: randomInt(0, list.size() - 1) on an empty list divided by zero
  RandomElement r;
  REQUIRE(r.randomInt(0, -1) == 0);
  REQUIRE(r.randomInt(5, 5) == 5);
  for (int i = 0; i < 100; ++i) {
    const int v = r.randomInt(2, 4);
    REQUIRE(v >= 2);
    REQUIRE(v <= 4);
  }
}

TEST_CASE("addHoleAtRandom with a pattern that could not be read")
{
  //B: as addHole() did: cv::cvtColor() threw on the empty matrix
  const QImage page = makeImage(64, 64);
  QImage out;
  REQUIRE_NOTHROW(out = dc::HoleDegradation::addHoleAtRandom(
                    page, QImage(), 0.f, 0,
                    dc::HoleDegradation::HoleType::CENTER,
                    dc::HoleDegradation::HoleSide::BORDER_TOP, Qt::black));
  REQUIRE(out == page);
}

TEST_CASE("The degradation dialogs list only image files")
{
  //B: any file was listed (a README, a .DS_Store), and loaded as an image
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  REQUIRE(makeImage(8, 8).save(dir.filePath(QStringLiteral("b.png"))));
  REQUIRE(makeImage(8, 8).save(dir.filePath(QStringLiteral("a.jpg"))));
  writeFile(dir.filePath(QStringLiteral("README.txt")), "not an image");
  writeFile(dir.filePath(QStringLiteral(".DS_Store")), "not an image");
  REQUIRE(QDir(dir.path()).mkdir(QStringLiteral("sub.png")));

  const QStringList expected = { QStringLiteral("a.jpg"), QStringLiteral("b.png") };
  REQUIRE(BlurFilterDialog::getDirectoryList(dir.path()) == expected);
  REQUIRE(HoleDegradationDialog::getDirectoryList(dir.path()) == expected);
}

TEST_CASE("BlurFilterDialog with blur examples that cannot be read")
{
  //B: the example was fitted however it was read: getRadiusFourier()
  // threw on the null image, from setOriginalImage()
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  QDir root(dir.path());
  REQUIRE(root.mkdir(QStringLiteral("blurExamples")));
  REQUIRE(root.mkdir(QStringLiteral("blurPatterns")));
  //the dialog starts on the second example
  for (const char *name : { "e1.png", "e2.png" }) {
    writeFile(root.filePath(QStringLiteral("blurExamples/") + QLatin1String(name)),
              "this is not a PNG file");
  }

  Core::ConfigurationManager::initialize(root.filePath(QStringLiteral("test.ini")));
  Core::ConfigurationManager::set(AppConfigMainGroup, AppConfigBlurImagesFolderKey,
                                  dir.path());
  REQUIRE(BlurFilterDialog::getBlurExamplesPath() ==
          root.absoluteFilePath(QStringLiteral("blurExamples")));

  BlurFilterDialog dialog;
  REQUIRE_NOTHROW(dialog.setOriginalImage(makeImage(300, 300)));
  //with no original image either
  BlurFilterDialog dialog2;
  REQUIRE_NOTHROW(QMetaObject::invokeMethod(&dialog2, "exampleChosen"));
}

TEST_CASE("FontEditorView::setCenterChar without a current font")
{
  //B: getCurrentFont() is null when no font is loaded, and its name was read
  REQUIRE(Context::FontContext::instance()->getCurrentFont() == nullptr);

  Models::Character ch;
  ch.setCharacterValue(QStringLiteral("a"));
  ch.add(new Models::CharacterData(makeImage(8, 8), 0));

  FontEditorController controller;
  FontEditorView view(&controller);
  REQUIRE_NOTHROW(view.setCenterChar(&ch));
}

int
main(int argc, char *argv[])
{
  QApplication app(argc, argv);

  return Catch::Session().run(argc, argv);
}
