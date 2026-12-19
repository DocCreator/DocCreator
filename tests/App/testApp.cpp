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

#include <cmath>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QPushButton>

#include "Assistant.hpp"
#include "Degradations/BlurFilterDialog.hpp"
#include "Degradations/Distortion3DModel/src/RandomScreenshotsParamsDialog.hpp"
#include "Degradations/GradientDomainDegradationDialog.hpp"
#include "Document/DocumentToXMLExporter.hpp"
#include "FontGenerator/Binarization.hpp"
#include "context/documentcontext.h"
#include "models/doc/document.h"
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

TEST_CASE("Assistant::imageBasenames are unique among the input images")
{
  //B: the images generated from scan.png and from scan.tif had the same
  // names, and the ones of the second overwrote the ones of the first
  const QStringList pics = { QStringLiteral("scan.png"), QStringLiteral("scan.tif"),
                             QStringLiteral("other.png"),
                             //the prefix scan.png takes
                             QStringLiteral("scan_png.jpg"),
                             //names that differ only by case (macOS and
                             //Windows file systems)
                             QStringLiteral("a.png"), QStringLiteral("A.png") };
  const QStringList expected = { QStringLiteral("scan_png_"), QStringLiteral("scan_tif_"),
                                 QStringLiteral("other_"),
                                 QStringLiteral("scan_png_1_"),
                                 QStringLiteral("a_png_"), QStringLiteral("A_png_1_") };
  REQUIRE(Assistant::imageBasenames(pics) == expected);
}

TEST_CASE("The Wolf-Jolion binarization of a flat image is white")
{
  //B: max_s was 0: the threshold was NaN, and the image came out black
  const cv::Mat flat(100, 120, CV_8UC1, cv::Scalar(200));
  for (auto version : { Binarization::NIBLACK, Binarization::SAUVOLA,
                        Binarization::WOLFJOLION }) {
    INFO("version " << version);
    cv::Mat out;
    Binarization::NiblackSauvolaWolfJolion(flat, out, version);
    REQUIRE(cv::countNonZero(out) == out.rows * out.cols);
  }
}

TEST_CASE("BlurFilterDialog gives a function its default coefficient")
{
  //B: the coefficient slider took the range of the new function with its
  // signal connected: ELLIPSE then SINUS gave 10, its minimum, and not 250
  BlurFilterDialog dialog;
  auto function = dialog.findChild<QComboBox *>(QStringLiteral("functionComboBox"));
  REQUIRE(function != nullptr);
  function->setCurrentIndex(static_cast<int>(dc::BlurFilter::Function::ELLIPSE));
  REQUIRE(dialog.getCoeff() == 0.f);
  function->setCurrentIndex(static_cast<int>(dc::BlurFilter::Function::SINUS));
  REQUIRE(dialog.getCoeff() == 250.f);
  function->setCurrentIndex(static_cast<int>(dc::BlurFilter::Function::ELLIPSE));
  REQUIRE(dialog.getCoeff() == 0.f);
}

TEST_CASE("BlurFilterDialog keeps the pattern chosen")
{
  //the pattern read from a file, chosen with its button, is the one used,
  //not one made again from the function
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  QDir root(dir.path());
  REQUIRE(root.mkdir(QStringLiteral("blurExamples")));
  REQUIRE(root.mkdir(QStringLiteral("blurPatterns")));
  QImage pattern(300, 300, QImage::Format_RGB32);
  pattern.fill(qRgb(10, 20, 30));
  for (const char *name : { "p1.png", "p2.png" }) {
    REQUIRE(pattern.save(root.filePath(QStringLiteral("blurPatterns/") + QLatin1String(name))));
  }
  Core::ConfigurationManager::initialize(root.filePath(QStringLiteral("test.ini")));
  Core::ConfigurationManager::set(AppConfigMainGroup, AppConfigBlurImagesFolderKey,
                                  dir.path());

  BlurFilterDialog dialog;
  dialog.setOriginalImage(makeImage(300, 300));
  auto next = dialog.findChild<QAbstractButton *>(QStringLiteral("nextPatternButton"));
  auto choose = dialog.findChild<QPushButton *>(QStringLiteral("patternButton"));
  REQUIRE(next != nullptr);
  REQUIRE(choose != nullptr);
  next->click();
  choose->click();
  REQUIRE(dialog.getPattern().pixel(150, 150) == qRgb(10, 20, 30));
}

TEST_CASE("GradientDomainDegradationDialog checks the folder of the stains")
{
  //B: the parent of the folder was checked, and OK was only refreshed by
  // the output file: a folder without images was accepted, and the image
  // saved unchanged
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  QDir root(dir.path());
  REQUIRE(root.mkdir(QStringLiteral("empty")));
  REQUIRE(root.mkdir(QStringLiteral("stains")));
  REQUIRE(makeImage(16, 16).save(root.filePath(QStringLiteral("stains/s.png"))));

  GradientDomainDegradationDialog dialog;
  dialog.setOriginalImage(makeImage(64, 64));
  auto stains = dialog.findChild<QLineEdit *>(QStringLiteral("lineEditStainsPath"));
  auto output = dialog.findChild<QLineEdit *>(QStringLiteral("lineEditOutput"));
  auto buttons = dialog.findChild<QDialogButtonBox *>(QStringLiteral("buttonBox"));
  REQUIRE(stains != nullptr);
  REQUIRE(output != nullptr);
  REQUIRE(buttons != nullptr);
  QPushButton *ok = buttons->button(QDialogButtonBox::Ok);

  output->setText(root.filePath(QStringLiteral("out.png")));
  stains->setText(root.filePath(QStringLiteral("stains")));
  REQUIRE(ok->isEnabled());
  stains->setText(root.filePath(QStringLiteral("empty")));
  REQUIRE_FALSE(ok->isEnabled());
  stains->setText(root.filePath(QStringLiteral("doesNotExist")));
  REQUIRE_FALSE(ok->isEnabled());
  stains->setText(root.filePath(QStringLiteral("stains")));
  REQUIRE(ok->isEnabled());
}

TEST_CASE("DocumentToXMLExporter numbers the documents, written or not")
{
  //B: the number only grew after a successful write, while the image
  // exporter's always did: after one failure, the ground truth of
  // image_<n>.png was truth_<n-1>.od
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  Doc::Document document;
  Doc::Document *previous = Context::DocumentContext::instance()->getCurrentDocument();
  Context::DocumentContext::instance()->setCurrentDocument(&document);

  const int first = DocumentToXMLExporter::_nb;
  DocumentToXMLExporter failing(QDir(dir.path()).filePath(QStringLiteral("doesNotExist")));
  failing.toXML();
  REQUIRE(DocumentToXMLExporter::_nb == first + 1);
  DocumentToXMLExporter exporter(dir.path());
  exporter.toXML();
  REQUIRE(DocumentToXMLExporter::_nb == first + 2);
  REQUIRE(QFileInfo::exists(QDir(dir.path()).filePath(
    QStringLiteral("truth_%1.od").arg(first + 1))));

  Context::DocumentContext::instance()->setCurrentDocument(previous);
}

TEST_CASE("RandomScreenshotsParamsDialog keeps theta inside +-pi/2")
{
  //B: theta went up to pi: the frames came out upside down, and lookAt()
  // is degenerate at +-pi/2
  RandomScreenshotsParamsDialog dialog;
  const QList<QDoubleSpinBox *> spinBoxes = dialog.findChildren<QDoubleSpinBox *>();
  REQUIRE(spinBoxes.size() == 4);
  for (QDoubleSpinBox *spinBox : spinBoxes)
    spinBox->setValue(10.);
  REQUIRE(dialog.getMaxTheta() < M_PI_2);
  REQUIRE(dialog.getMaxPhy() > 3.f); //phi is not limited
  for (QDoubleSpinBox *spinBox : spinBoxes)
    spinBox->setValue(-10.);
  REQUIRE(dialog.getMinTheta() > -M_PI_2);
}

int
main(int argc, char *argv[])
{
  QApplication app(argc, argv);

  return Catch::Session().run(argc, argv);
}
