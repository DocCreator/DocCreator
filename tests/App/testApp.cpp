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
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <functional>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QInputDialog>
#include <QMessageBox>
#include <QPointer>
#include <QLabel>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QSlider>

#include "Assistant.hpp"
#include "Degradations/BleedThroughQ.hpp"
#include "Degradations/BlurFilterDialog.hpp"
#include "Degradations/BlurFilterQ.hpp"
#include "Degradations/Distortion3DModel/src/GLWidget.hpp"
#include "Degradations/Distortion3DModel/src/Mesh2SurfaceMesh.hpp"
#include "Degradations/Distortion3DModel/src/MeshWindow.hpp"
#include "Degradations/Distortion3DModel/src/RandomScreenshotsParamsDialog.hpp"
#include "Degradations/GradientDomainDegradationDialog.hpp"
#include "Document/DocumentController.hpp"
#include "Document/DocumentPropertiesView.hpp"
#include "Document/DocumentToXMLExporter.hpp"
#include "Document/DocumentView.hpp"
#include "Document/GraphicView.hpp"
#include "FontGenerator/Binarization.hpp"
#include "FontGenerator/OCRDialog.hpp"
#include "FontGenerator/OCRSettingsDialog.hpp"
#include "FontGenerator/StructureDetection.hpp"
#include "context/documentcontext.h"
#include "models/doc/document.h"
#include "models/doc/docstyle.h"
#include "models/doc/page.h"
#include "models/doc/docparagraph.h"
#include "models/doc/docstring.h"
#include "models/doc/doccharacter.h"
#include "models/doc/doccomponent.h"
#include "models/doc/doccomponentblock.h"
#include "models/font.h"
#include "VirtualKeyboard/ControlButtonView.hpp"
#include "VirtualKeyboard/KeyboardView.hpp"
#include "Degradations/HoleDegradationDialog.hpp"
#include "Degradations/HoleDegradationQ.hpp"
#include "Mesh.hpp" //makeSphereMesh()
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

TEST_CASE("A transparent hole stays transparent")
{
  //B: the image was converted to three channels: a hole of colour alpha 0
  // (the "transparent" button of the dialog) was opaque white
  QImage page(40, 40, QImage::Format_RGB32);
  page.fill(qRgb(100, 150, 200));
  QImage pattern(40, 40, QImage::Format_RGB32);
  pattern.fill(Qt::white);
  for (int y = 10; y < 20; ++y)
    for (int x = 10; x < 20; ++x)
      pattern.setPixel(x, y, qRgb(0, 0, 0));

  const QImage holed = dc::HoleDegradation::addHole(
    page, pattern, QPoint(0, 0), 0, dc::HoleDegradation::HoleType::CENTER,
    dc::HoleDegradation::HoleSide::BORDER_TOP, QColor(255, 255, 255, 0),
    QImage(), 0, 0.f);
  REQUIRE(holed.size() == page.size());
  REQUIRE(qAlpha(holed.pixel(15, 15)) == 0);
  REQUIRE(holed.pixel(30, 30) == qRgb(100, 150, 200)); //outside the hole

  //an opaque colour, as before
  const QImage opaque = dc::HoleDegradation::addHole(
    page, pattern, QPoint(0, 0), 0, dc::HoleDegradation::HoleType::CENTER,
    dc::HoleDegradation::HoleSide::BORDER_TOP, QColor(10, 20, 30),
    QImage(), 0, 0.f);
  REQUIRE(opaque.pixel(15, 15) == qRgb(10, 20, 30));
  REQUIRE(opaque.pixel(30, 30) == qRgb(100, 150, 200));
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

  //deletes the settings before the directory: deleted after it, they
  //would make it again, to be written there
  QObject settingsOwner;
  Core::ConfigurationManager::initialize(root.filePath(QStringLiteral("test.ini")), &settingsOwner);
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

TEST_CASE("Removing a block deletes it and the views forget it")
{
  //B: the block was taken off its page, and never deleted. It is deleted
  // after the view is redrawn, which must then hold no pointer to it (run
  // under AddressSanitizer)
  Doc::Document doc;
  doc.add(new Doc::Page(&doc));
  DocumentController controller(&doc);
  DocumentView view(&controller);
  GraphicView graphic(&controller, &view);
  view.setGraphicView(&graphic);

  controller.addTextBlock(10, 10, 100, 50);
  controller.addTextBlock(10, 100, 100, 50);
  REQUIRE(doc.currentPage()->getTextBlocks().size() == 2);
  controller.removeCurrentBlock();
  REQUIRE(doc.currentPage()->getTextBlocks().size() == 1);
  REQUIRE(doc.currentBlock() == nullptr);
  //the views are redrawn with the remaining block only
  view.drawElement(&doc, true);
  doc.currentPage()->setCurrentBlock(doc.currentPage()->getTextBlocks().first());
  controller.removeCurrentBlock();
  REQUIRE(doc.currentPage()->getTextBlocks().isEmpty());
  view.drawElement(&doc, true);
}

TEST_CASE("A change of font gives the text block a style of the document")
{
  //B: DocumentController::update() allocated a style that the paragraph
  // only pointed to: it leaked, one per change of font
  Doc::Document doc;
  doc.add(new Doc::Page(&doc));
  DocumentController controller(&doc);
  DocumentView view(&controller);
  GraphicView graphic(&controller, &view);
  view.setGraphicView(&graphic);
  controller.addTextBlock(10, 10, 100, 50);

  Context::FontContext *fonts = Context::FontContext::instance();
  REQUIRE(fonts->getCurrentFont() == nullptr);
  REQUIRE(fonts->addFont(new Models::Font(QStringLiteral("testFont"))));
  fonts->addObserver(&controller);
  fonts->setCurrentFont(QStringLiteral("testFont"));
  fonts->setCurrentFont(QStringLiteral("testFont"));
  fonts->removeObserver(&controller);
  fonts->clear();

  int numStyles = 0;
  for (Doc::DocStyle *style : doc.getStyles()) {
    if (style->getFontName() == QLatin1String("testFont"))
      ++numStyles;
  }
  REQUIRE(numStyles == 1);
}

TEST_CASE("A component block without a size gets the extent of its components")
{
  //B: a block of width (or height) 0 was given its own width, 0 again,
  // and its pixmap was null
  Doc::Document doc;
  doc.add(new Doc::Page(&doc));
  DocumentController controller(&doc);
  DocumentView view(&controller);
  GraphicView graphic(&controller, &view);
  view.setGraphicView(&graphic);

  auto block = new Doc::DocComponentBlock(&doc, 0, 0, 10, 20);
  Doc::Scanlines scanlines;
  scanlines[20] = { 10, 30 };
  scanlines[25] = { 12, 40 };
  block->add(new Doc::DocComponent(scanlines, 0, &doc));
  doc.add(block);
  view.drawElement(&doc, true);

  REQUIRE(block->width() == 31);
  REQUIRE(block->height() == 6);
}

TEST_CASE("Tab on the virtual keyboard inserts spaces")
{
  //B: the tab character was added as a character of the font, which has
  // none: nothing was inserted
  Doc::Document doc;
  doc.add(new Doc::Page(&doc));
  DocumentController controller(&doc);
  DocumentView view(&controller);
  GraphicView graphic(&controller, &view);
  view.setGraphicView(&graphic);
  controller.addTextBlock(10, 10, 200, 50);

  Context::FontContext *fonts = Context::FontContext::instance();
  REQUIRE(fonts->getCurrentFont() == nullptr);
  auto font = new Models::Font(QStringLiteral("keyboardFont"));
  font->addCharacter(QStringLiteral(" "), new Models::CharacterData(makeImage(6, 10), 0));
  REQUIRE(fonts->addFont(font));
  fonts->setCurrentFont(QStringLiteral("keyboardFont"));

  KeyboardView keyboard;
  keyboard.setDocumentController(&controller);
  keyboard.addControlButton(Qt::Key_Tab, new ControlButtonView(&keyboard, Qt::Key_Tab));
  keyboard.processControlButton(Qt::Key_Tab);

  QString text;
  for (Doc::DocParagraph *paragraph : doc.currentPage()->getTextBlocks().first()->getParagraphs())
    for (Doc::DocString *string : paragraph->getStrings())
      for (Doc::DocCharacter *character : string->getCharacters())
        text += character->getDisplay();
  fonts->clear();
  REQUIRE(!text.isEmpty());
  REQUIRE(text.trimmed().isEmpty());
}

TEST_CASE("The properties panel sets only valid values that change")
{
  //B: every focus out set the value, and marked the document modified,
  // changed or not; the line spacing took any text, and -1, shown without
  // a block, was set once there was one
  Doc::Document doc;
  doc.add(new Doc::Page(&doc));
  DocumentController controller(&doc);
  DocumentView view(&controller);
  GraphicView graphic(&controller, &view);
  view.setGraphicView(&graphic);
  controller.addTextBlock(10, 10, 200, 50);
  controller.setBlockMarginTop(5);

  DocumentPropertiesView properties(&controller);
  properties.update();
  //in the order of their construction: page width and height, line
  //spacing, then the margins
  const QList<QLineEdit *> edits = properties.findChildren<QLineEdit *>();
  REQUIRE(edits.size() == 7);
  QLineEdit *lineSpacing = edits.at(2);
  QLineEdit *marginTop = edits.at(3);
  REQUIRE(marginTop->text() == QLatin1String("5"));

  Context::DocumentContext *context = Context::DocumentContext::instance();
  context->setModified(false);
  emit marginTop->editingFinished();
  emit marginTop->returnPressed();
  REQUIRE_FALSE(context->modified());

  marginTop->setText(QStringLiteral("12"));
  emit marginTop->editingFinished();
  REQUIRE(controller.getBlockMarginTop() == 12);
  REQUIRE(context->modified());

  context->setModified(false);
  for (const char *invalid : { "-1", "abc", "" }) {
    INFO(invalid);
    marginTop->setText(QLatin1String(invalid));
    emit marginTop->editingFinished();
    REQUIRE(controller.getBlockMarginTop() == 12);
    lineSpacing->setText(QLatin1String(invalid));
    REQUIRE_FALSE(lineSpacing->hasAcceptableInput());
  }
  REQUIRE_FALSE(context->modified());
}

TEST_CASE("The wizard opens without a box, and without the ground truth folder")
{
  //B: with no mesh in the meshes folder, the constructor showed an error
  // box, even if the 3D distortion was never used (and this test waited
  // for it). A box is closed, and said, instead.
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  //a configuration of its own, with an empty meshes folder
  //deletes the settings before the directory: deleted after it, they
  //would make it again, to be written there
  QObject settingsOwner;
  Core::ConfigurationManager::initialize(QDir(dir.path()).filePath(QStringLiteral("test.ini")), &settingsOwner);
  Core::ConfigurationManager::set(AppConfigMainGroup, AppConfigMeshFolderKey, dir.path());
  QStringList boxes;
  QTimer closer;
  QObject::connect(&closer, &QTimer::timeout, [&boxes] {
    if (QWidget *modal = QApplication::activeModalWidget()) {
      boxes << modal->windowTitle();
      modal->close();
    }
  });
  closer.start(100);

  {
    Assistant assistant(nullptr);
    INFO(boxes.join(QStringLiteral(", ")).toStdString());
    REQUIRE(boxes.isEmpty());

    //B: the ground truth folder was asked for, and never used
    for (const char *name : { "CheckGT", "FolderGTTextSemi", "gtFilePath", "btnChooseGTDir" }) {
      INFO(name);
      auto w = assistant.findChild<QWidget *>(QString::fromLatin1(name));
      REQUIRE(w != nullptr);
      REQUIRE(w->isHidden());
    }
  }
}

TEST_CASE("The wizard keeps a phantom occurrence typed in its spin box")
{
  //B: 0.29 gave the slider 28 (0.29 * 100 = 28.99..., truncated), which
  // set the spin box back to 0.28, the value the generation used
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  //deletes the settings before the directory: deleted after it, they
  //would make it again, to be written there
  QObject settingsOwner;
  Core::ConfigurationManager::initialize(QDir(dir.path()).filePath(QStringLiteral("test.ini")), &settingsOwner);
  Core::ConfigurationManager::set(AppConfigMainGroup, AppConfigMeshFolderKey, dir.path());
  Assistant assistant(nullptr);
  auto spinBox = assistant.findChild<QDoubleSpinBox *>(QStringLiteral("Phantom_occurenceSB"));
  auto slider = assistant.findChild<QSlider *>(QStringLiteral("Phantom_occurenceSlider"));
  REQUIRE(spinBox != nullptr);
  REQUIRE(slider != nullptr);
  for (const double typed : { 0.29, 0.57, 0.58, 1.0, 0.01 }) {
    INFO("typed " << typed);
    spinBox->setValue(typed);
    REQUIRE(spinBox->value() == typed);
    REQUIRE(slider->value() == qRound(typed * slider->maximum()));
  }
  slider->setValue(42);
  REQUIRE(spinBox->value() == 0.42);
}

namespace {

  //Clicks @a button, and chooses @a path in the folder dialog it opens.
  void
  chooseFolder(QPushButton *button, const QString &path)
  {
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&timer, path]() {
      if (auto dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget())) {
        timer.stop();
        dialog->setDirectory(path);
        static_cast<QDialog *>(dialog)->accept(); //protected in QFileDialog
      }
    });
    timer.start(10);
    button->click();
    timer.stop();
  }

  QImage
  labelImage(const QLabel *label)
  {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return label->pixmap().toImage();
#else
    return label->pixmap() ? label->pixmap()->toImage() : QImage();
#endif
  }

} //namespace

TEST_CASE("The wizard's bleed-through previews follow their sliders")
{
  //B: the previews were updated on the release of a slider only, not on a
  // change with the keyboard or the wheel; and the two shared the image
  // each continued from, when its number of iterations went up. (A debug
  // assert also fired on images smaller than the preview, 209x319.)
  for (const QSize size : { QSize(400, 500), QSize(120, 90) }) {
    INFO("images of " << size.width() << "x" << size.height());
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QDir root(dir.path());
    QImage recto(size, QImage::Format_RGB32);
    recto.fill(qRgb(230, 230, 230));
    QImage verso(size, QImage::Format_RGB32);
    for (int y = 0; y < size.height(); ++y)
      for (int x = 0; x < size.width(); ++x)
        verso.setPixel(x, y, ((x / 5 + y / 7) % 2) ? qRgb(0, 0, 0) : qRgb(255, 255, 255));
    const QString images = root.filePath(QStringLiteral("images"));
    REQUIRE(QDir().mkpath(images));
    REQUIRE(recto.save(QDir(images).filePath(QStringLiteral("a.png"))));
    REQUIRE(verso.save(QDir(images).filePath(QStringLiteral("b.png"))));
    //deletes the settings before the directory: deleted after it, they
    //would make it again, to be written there
    QObject settingsOwner;
    Core::ConfigurationManager::initialize(root.filePath(QStringLiteral("test.ini")), &settingsOwner);
    Core::ConfigurationManager::set(AppConfigMainGroup, AppConfigMeshFolderKey, dir.path());

    Assistant assistant(nullptr);
    auto button = assistant.findChild<QPushButton *>(QStringLiteral("btnChooseInputImageDir"));
    auto minSlider = assistant.findChild<QSlider *>(QStringLiteral("BleedMin"));
    auto maxSlider = assistant.findChild<QSlider *>(QStringLiteral("BleedMax"));
    auto minLabel = assistant.findChild<QLabel *>(QStringLiteral("BleedMinPreviewLabel"));
    auto maxLabel = assistant.findChild<QLabel *>(QStringLiteral("BleedMaxPreviewLabel"));
    REQUIRE(button != nullptr);
    REQUIRE(minSlider != nullptr);
    REQUIRE(maxSlider != nullptr);
    REQUIRE(minLabel != nullptr);
    REQUIRE(maxLabel != nullptr);
    chooseFolder(button, images);
    auto path = assistant.findChild<QLineEdit *>(QStringLiteral("inputImagePath"));
    REQUIRE(path != nullptr);
    REQUIRE(path->text() == images);
    REQUIRE_FALSE(labelImage(maxLabel).isNull());

    //as the keyboard or the wheel do: no slider is pressed
    minSlider->setValue(1);
    maxSlider->setValue(2);
    const QImage max2 = labelImage(maxLabel);
    maxSlider->setValue(30);
    const QImage max30 = labelImage(maxLabel);
    REQUIRE(max30 != max2);

    //one step at a time, then from zero, then continued
    for (int v = 2; v <= 6; ++v)
      minSlider->setValue(v);
    const QImage min6 = labelImage(minLabel);
    REQUIRE(labelImage(maxLabel) == max30); //the other preview is its own
    minSlider->setValue(4);
    minSlider->setValue(6);
    REQUIRE(labelImage(minLabel) == min6);
    maxSlider->setValue(6);
    REQUIRE(labelImage(maxLabel) == min6);
  }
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

TEST_CASE("The binarizations of an image smaller than their window")
{
  //B: an image narrower than the window was read and written out of range
  // (cf the ASan build); one shorter than it was already white
  for (const cv::Size size : { cv::Size(1, 1), cv::Size(5, 200), cv::Size(39, 200),
                               cv::Size(200, 5), cv::Size(40, 40), cv::Size(41, 41) }) {
    INFO("size " << size.width << "x" << size.height);
    cv::Mat img(size, CV_8UC1, cv::Scalar(200));
    img.at<uchar>(0, 0) = 10;
    for (auto version : { Binarization::NIBLACK, Binarization::SAUVOLA,
                          Binarization::WOLFJOLION }) {
      INFO("version " << version);
      cv::Mat out;
      Binarization::NiblackSauvolaWolfJolion(img, out, version);
      REQUIRE(out.size() == img.size());
      REQUIRE(out.type() == CV_8UC1);
    }
  }
}

TEST_CASE("StructureDetection::getWordBlocks finds every word")
{
  //B: the first word was skipped, and the lines of a part of an image
  // were read cols bytes apart
  //three words of four letter-like strokes each, drawn without a font
  //(a CI runner may have none)
  cv::Mat bin(100, 400, CV_8UC1, cv::Scalar(255));
  for (int word = 0; word < 3; ++word) {
    for (int letter = 0; letter < 4; ++letter) {
      const int x0 = 20 + word * 120 + letter * 22;
      bin(cv::Rect(x0, 35, 4, 30)).setTo(0);
      bin(cv::Rect(x0, 35, 14, 4)).setTo(0);
    }
  }
  const std::vector<cv::Rect> words = StructureDetection::getWordBlocks(bin);
  REQUIRE(words.size() == 3);
  REQUIRE(words.front().x < 60); //the first word

  //the same text, as a part of a larger image
  cv::Mat larger(300, 700, CV_8UC1, cv::Scalar(255));
  bin.copyTo(larger(cv::Rect(150, 100, bin.cols, bin.rows)));
  const cv::Mat part = larger(cv::Rect(150, 100, bin.cols, bin.rows));
  REQUIRE_FALSE(part.isContinuous());
  const std::vector<cv::Rect> partWords = StructureDetection::getWordBlocks(part);
  REQUIRE(partWords.size() == words.size());
  for (size_t i = 0; i < words.size(); ++i)
    REQUIRE(partWords[i] == words[i]);

  REQUIRE(StructureDetection::getWordBlocks(cv::Mat()).empty());
}

TEST_CASE("BleedThroughQ leaves its verso as it was loaded")
{
  //B: apply() replaced the verso by its copy scaled to the recto: a recto
  // of another size then got the verso scaled from that copy
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  const QDir root(dir.path());
  //a pattern that scaling to 20x15 and back (nearest neighbour) does not
  //give back, and enough iterations for the verso to show
  QImage verso(200, 150, QImage::Format_RGB32);
  for (int y = 0; y < verso.height(); ++y)
    for (int x = 0; x < verso.width(); ++x)
      verso.setPixel(x, y, ((x / 7 + y / 6) % 2) ? qRgb(0, 0, 0) : qRgb(255, 255, 255));
  REQUIRE(verso.save(root.filePath(QStringLiteral("verso.png"))));
  QImage small(20, 15, QImage::Format_RGB32);
  small.fill(Qt::white);
  REQUIRE(small.save(root.filePath(QStringLiteral("small.png"))));
  QImage big(200, 150, QImage::Format_RGB32);
  big.fill(Qt::white);
  REQUIRE(big.save(root.filePath(QStringLiteral("big.png"))));

  dc::BleedThroughQ twice(40);
  twice.setVerso(root.filePath(QStringLiteral("verso.png")));
  REQUIRE_FALSE(twice.apply(root.filePath(QStringLiteral("small.png"))).isNull());
  const QImage afterSmall = twice.apply(root.filePath(QStringLiteral("big.png")));

  dc::BleedThroughQ once(40);
  once.setVerso(root.filePath(QStringLiteral("verso.png")));
  const QImage direct = once.apply(root.filePath(QStringLiteral("big.png")));
  REQUIRE_FALSE(direct.isNull());
  INFO("direct differs from the recto: " << (direct.convertToFormat(QImage::Format_RGB32) != big));
  REQUIRE(direct.convertToFormat(QImage::Format_RGB32) != big);
  REQUIRE(afterSmall == direct);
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

TEST_CASE("BlurFilterDialog measures the fit to the example on the image shown")
{
  //B: the fit was measured on the image blurred with the previous kernel
  // size, before the image was blurred with the new one
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  QDir root(dir.path());
  REQUIRE(root.mkdir(QStringLiteral("blurExamples")));
  REQUIRE(root.mkdir(QStringLiteral("blurPatterns")));
  //noise: all the frequencies, which the blur takes away
  QImage original(400, 400, QImage::Format_RGB32);
  uint32_t state = 12345;
  for (int y = 0; y < original.height(); ++y)
    for (int x = 0; x < original.width(); ++x) {
      state = state * 1664525u + 1013904223u;
      const int v = static_cast<int>(state >> 24);
      original.setPixel(x, y, qRgb(v, v, v));
    }
  const QImage example =
    dc::BlurFilter::blur(original, dc::BlurFilter::Method::GAUSSIAN, 9);
  //the dialog starts on the second example
  for (const char *name : { "e1.png", "e2.png" }) {
    REQUIRE(example.save(root.filePath(QStringLiteral("blurExamples/") + QLatin1String(name))));
  }
  //deletes the settings before the directory: deleted after it, they
  //would make it again, to be written there
  QObject settingsOwner;
  Core::ConfigurationManager::initialize(root.filePath(QStringLiteral("test.ini")), &settingsOwner);
  Core::ConfigurationManager::set(AppConfigMainGroup, AppConfigBlurImagesFolderKey,
                                  dir.path());

  BlurFilterDialog dialog;
  dialog.setOriginalImage(original);
  dialog.show();
  REQUIRE(QMetaObject::invokeMethod(&dialog, "advancedOptionsClicked"));
  auto chooseExample = dialog.findChild<QPushButton *>(QStringLiteral("exampleButton"));
  auto slider = dialog.findChild<QSlider *>(QStringLiteral("kernelSizeSlider"));
  auto fitLabel = dialog.findChild<QLabel *>(QStringLiteral("fitLabel"));
  REQUIRE(chooseExample != nullptr);
  REQUIRE(slider != nullptr);
  REQUIRE(fitLabel != nullptr);
  chooseExample->click();
  REQUIRE(dialog.getMode() == dc::BlurFilter::Mode::COMPLETE);

  const float exampleRadius = dc::BlurFilter::getRadiusFourier(example);
  bool someFit = false;
  bool someNot = false;
  for (const int size : { 1, 9, 25, 9, 1, 9 }) {
    INFO("kernel size " << size);
    slider->setValue(size);
    REQUIRE(dialog.getKernelSize() == size);
    const float radius = dc::BlurFilter::getRadiusFourier(
      dc::BlurFilter::blur(original, dialog.getMethod(), size));
    const bool fits = radius > exampleRadius - dc::BlurFilter::INTERVAL_FOURIER &&
                      radius < exampleRadius + dc::BlurFilter::INTERVAL_FOURIER;
    (fits ? someFit : someNot) = true;
    REQUIRE(fitLabel->isVisible() == fits);
  }
  //(else the test would not tell one image from the other)
  REQUIRE(someFit);
  REQUIRE(someNot);

  //an even size is set back to the odd one below it
  slider->setValue(8);
  REQUIRE(dialog.getKernelSize() == 7);
  REQUIRE(slider->value() == 7);
}

namespace {

  //rejects @a w if it is a dialog, closes it otherwise
  void
  dismiss(QWidget *w)
  {
    if (auto dialog = qobject_cast<QDialog *>(w))
      dialog->reject();
    else
      w->close();
  }

  /*
    Answers the modal dialogs opened while it exists, in order, with
    @a answers: each is called with the dialog, and returns whether it
    handled it. The dialogs seen are listed in seen (their class names).
  */
  class ModalAnswerer
  {
  public:
    explicit ModalAnswerer(QList<std::function<void(QWidget *)>> answers)
      : _answers(std::move(answers))
    {
      QObject::connect(&_timer, &QTimer::timeout, [this] {
        QWidget *modal = QApplication::activeModalWidget();
        if (modal == nullptr || modal == _last)
          return;
        _last = modal;
        seen << QString::fromLatin1(modal->metaObject()->className());
        if (!_answers.isEmpty())
          _answers.takeFirst()(modal);
        else
          dismiss(modal);
      });
      _timer.start(10);
    }
    QStringList seen;

  private:
    QList<std::function<void(QWidget *)>> _answers;
    QTimer _timer;
    QPointer<QWidget> _last;
  };

} //namespace

TEST_CASE("BlurFilterDialog asks before overwriting a pattern and says nothing on a cancel")
{
  //B: the existing file looked for was the name typed, without the ".png"
  // added: "foo" overwrote foo.png without a question. And a cancel showed
  // a critical box
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  QDir root(dir.path());
  REQUIRE(root.mkdir(QStringLiteral("blurExamples")));
  REQUIRE(root.mkdir(QStringLiteral("blurPatterns")));
  QImage existing(20, 20, QImage::Format_RGB32);
  existing.fill(qRgb(1, 2, 3));
  const QString fooPath = root.filePath(QStringLiteral("blurPatterns/foo.png"));
  REQUIRE(existing.save(fooPath));
  //deletes the settings before the directory: deleted after it, they
  //would make it again, to be written there
  QObject settingsOwner;
  Core::ConfigurationManager::initialize(root.filePath(QStringLiteral("test.ini")), &settingsOwner);
  Core::ConfigurationManager::set(AppConfigMainGroup, AppConfigBlurImagesFolderKey,
                                  dir.path());

  BlurFilterDialog dialog;
  dialog.setOriginalImage(makeImage(300, 300));
  auto save = dialog.findChild<QPushButton *>(QStringLiteral("saveButton"));
  REQUIRE(save != nullptr);
  {
    ModalAnswerer answerer({
      //(no REQUIRE here: these run from a timer, inside Qt, which an
      //exception would go through; the dialogs seen are checked below)
      [](QWidget *w) { //the name
        if (auto input = qobject_cast<QInputDialog *>(w)) {
          input->setTextValue(QStringLiteral("foo"));
          input->accept();
        }
        else {
          dismiss(w);
        }
      },
      [](QWidget *w) { //"overwrite ?": no
        if (auto box = qobject_cast<QMessageBox *>(w)) {
          box->button(QMessageBox::No)->click();
        }
        else {
          dismiss(w);
        }
      },
      [](QWidget *w) { //the name, again: cancelled
        dismiss(w);
      },
    });
    save->click();
    REQUIRE(answerer.seen == QStringList({ QStringLiteral("QInputDialog"),
                                           QStringLiteral("QMessageBox"),
                                           QStringLiteral("QInputDialog") }));
  }
  REQUIRE(QImage(fooPath).pixel(5, 5) == qRgb(1, 2, 3));
}

TEST_CASE("A cancelled file dialog leaves its field as it was")
{
  //B: the empty name a cancel gives was put in the field
  GradientDomainDegradationDialog dialog;
  auto output = dialog.findChild<QLineEdit *>(QStringLiteral("lineEditOutput"));
  auto choose = dialog.findChild<QPushButton *>(QStringLiteral("pushButtonOutput"));
  REQUIRE(output != nullptr);
  REQUIRE(choose != nullptr);
  output->setText(QStringLiteral("/somewhere/out.png"));
  {
    ModalAnswerer answerer({ [](QWidget *w) { dismiss(w); } });
    choose->click();
    REQUIRE(answerer.seen.size() == 1);
  }
  REQUIRE(output->text() == QLatin1String("/somewhere/out.png"));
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
  //deletes the settings before the directory: deleted after it, they
  //would make it again, to be written there
  QObject settingsOwner;
  Core::ConfigurationManager::initialize(root.filePath(QStringLiteral("test.ini")), &settingsOwner);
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

TEST_CASE("surfaceMesh2Mesh gives back every triangle")
{
  //B: the index of the triangle was not incremented: each face was
  // written over the first, and the others stayed 0
  const Mesh sphere = makeSphereMesh(1.f, 6, 8, false);
  REQUIRE(sphere.numTriangles() > 2);
  surface_mesh::Surface_mesh sm;
  mesh2surfaceMesh(sphere, sm);
  Mesh back;
  surfaceMesh2Mesh(sm, back);
  REQUIRE(back.numVertices() == sphere.numVertices());
  REQUIRE(back.numTriangles() == sphere.numTriangles());
  REQUIRE(std::equal(back.triangles.begin(), back.triangles.end(),
                     sphere.triangles.begin()));
}

TEST_CASE("The texture matrix of the 3D window does not shear")
{
  //B: the scale was applied to the cosines only: with two scales and a
  // rotation, the axes of the texture were no longer perpendicular
  const Eigen::Matrix3f m = MeshWindow::textureMatrix(0.25f, -0.5f, 2.f, 0.5f, 30.f);
  const Eigen::Vector2f u = m.block<2, 1>(0, 0); //image of the u axis
  const Eigen::Vector2f v = m.block<2, 1>(0, 1); //image of the v axis
  REQUIRE(std::abs(u.dot(v)) < 1e-5f);
  REQUIRE(std::abs(u.norm() - 2.f) < 1e-5f);
  REQUIRE(std::abs(v.norm() - 0.5f) < 1e-5f);
  REQUIRE(m(0, 2) == 0.25f);
  REQUIRE(m(1, 2) == -0.5f);
  //without a rotation, the scales alone
  const Eigen::Matrix3f s = MeshWindow::textureMatrix(0.f, 0.f, 2.f, 0.5f, 0.f);
  REQUIRE(s(0, 0) == 2.f);
  REQUIRE(s(1, 1) == 0.5f);
  REQUIRE(s(0, 1) == 0.f);
  REQUIRE(s(1, 0) == 0.f);
}

TEST_CASE("The selection cursor of the 3D view goes with it")
{
  //B: it was the application's override cursor, a cross over all the
  // windows once the 3D window was closed in selection mode
  REQUIRE(QGuiApplication::overrideCursor() == nullptr);
  {
    GLWidget view;
    QKeyEvent press(QEvent::KeyPress, Qt::Key_S, Qt::NoModifier, QStringLiteral("s"));
    QCoreApplication::sendEvent(&view, &press);
    REQUIRE(view.cursor().shape() == Qt::CrossCursor);
    REQUIRE(QGuiApplication::overrideCursor() == nullptr);
    QCoreApplication::sendEvent(&view, &press);
    REQUIRE(view.cursor().shape() == Qt::ArrowCursor);
    QCoreApplication::sendEvent(&view, &press);
    REQUIRE(view.cursor().shape() == Qt::CrossCursor);
    //closed in selection mode
  }
  REQUIRE(QGuiApplication::overrideCursor() == nullptr);
}

namespace {

  //sets TESSDATA_PREFIX while it exists, or unsets it for a null @a value
  class TessdataPrefix
  {
  public:
    explicit TessdataPrefix(const QString &value)
      : _had(qEnvironmentVariableIsSet("TESSDATA_PREFIX"))
      , _old(qgetenv("TESSDATA_PREFIX"))
    {
      if (value.isNull())
        qunsetenv("TESSDATA_PREFIX");
      else
        qputenv("TESSDATA_PREFIX", value.toLocal8Bit());
    }
    ~TessdataPrefix()
    {
      if (_had)
        qputenv("TESSDATA_PREFIX", _old);
      else
        qunsetenv("TESSDATA_PREFIX");
    }
    TessdataPrefix(const TessdataPrefix &) = delete;
    TessdataPrefix &operator=(const TessdataPrefix &) = delete;

  private:
    bool _had;
    QByteArray _old;
  };

  struct OCRSettingsState
  {
    QStringList languages;
    bool okEnabled;
    QString tessdataDir;
  };

  OCRSettingsState
  ocrSettings(const QString &configured)
  {
    OCRSettingsDialog dialog(nullptr, configured);
    auto combo = dialog.findChild<QComboBox *>();
    auto buttons = dialog.findChild<QDialogButtonBox *>();
    REQUIRE(combo != nullptr);
    REQUIRE(buttons != nullptr);
    OCRSettingsState state;
    for (int i = 0; i < combo->count(); ++i)
      state.languages << combo->itemText(i);
    state.okEnabled = buttons->button(QDialogButtonBox::Ok)->isEnabled();
    state.tessdataDir = dialog.tessdataDir();
    return state;
  }

} //namespace

TEST_CASE("OCRSettingsDialog finds the languages from either directory")
{
  //B: the directory had to be the parent of "tessdata": TESSDATA_PREFIX
  // set the tesseract 4 and 5 way, to the tessdata directory itself, gave
  // no language, and was used even then instead of the configured one.
  // With no directory, OK stayed enabled with no language.
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  QDir root(dir.path());
  REQUIRE(root.mkpath(QStringLiteral("parent/tessdata")));
  REQUIRE(root.mkdir(QStringLiteral("models")));
  writeFile(root.filePath(QStringLiteral("parent/tessdata/fra.traineddata")), "x");
  writeFile(root.filePath(QStringLiteral("parent/tessdata/eng.traineddata")), "x");
  writeFile(root.filePath(QStringLiteral("models/deu.traineddata")), "x");
  const QString parent = root.filePath(QStringLiteral("parent"));
  const QString tessdata = QDir(root.filePath(QStringLiteral("parent/tessdata"))).absolutePath();
  const QString models = QDir(root.filePath(QStringLiteral("models"))).absolutePath();
  const QStringList engFra = { QStringLiteral("eng"), QStringLiteral("fra") };

  SECTION("TESSDATA_PREFIX, the tessdata directory")
  {
    TessdataPrefix env(tessdata);
    const OCRSettingsState s = ocrSettings(QString());
    REQUIRE(s.languages == engFra);
    REQUIRE(s.okEnabled);
    REQUIRE(s.tessdataDir == tessdata);
  }
  SECTION("TESSDATA_PREFIX, its parent")
  {
    TessdataPrefix env(parent);
    const OCRSettingsState s = ocrSettings(QString());
    REQUIRE(s.languages == engFra);
    REQUIRE(s.tessdataDir == tessdata);
  }
  SECTION("a directory of another name")
  {
    TessdataPrefix env(models);
    const OCRSettingsState s = ocrSettings(parent);
    REQUIRE(s.languages == QStringList{ QStringLiteral("deu") });
    REQUIRE(s.tessdataDir == models);
  }
  SECTION("TESSDATA_PREFIX without languages: the configured directory")
  {
    TessdataPrefix env(root.filePath(QStringLiteral("doesNotExist")));
    const OCRSettingsState s = ocrSettings(parent);
    REQUIRE(s.languages == engFra);
    REQUIRE(s.tessdataDir == tessdata);
  }
  SECTION("no directory")
  {
    TessdataPrefix env{ QString() };
    const OCRSettingsState s = ocrSettings(QString());
    REQUIRE(s.languages.isEmpty());
    REQUIRE_FALSE(s.okEnabled);
    REQUIRE(s.tessdataDir.isEmpty());
  }
  SECTION("a directory without languages")
  {
    TessdataPrefix env{ QString() };
    const OCRSettingsState s = ocrSettings(dir.path());
    REQUIRE(s.languages.isEmpty());
    REQUIRE_FALSE(s.okEnabled);
  }
}

TEST_CASE("OCRDialog initializes tesseract with the directory of the settings")
{
  //the directory given by OCRSettingsDialog, whatever its name
  const QString eng = QStringLiteral(TESSDATA_TEST_DIR "/eng.traineddata");
  if (!QFileInfo::exists(eng)) {
    SKIP("no " << eng.toStdString());
  }
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  QDir root(dir.path());
  REQUIRE(root.mkdir(QStringLiteral("models")));
  REQUIRE(QFile::copy(eng, root.filePath(QStringLiteral("models/eng.traineddata"))));

  TessdataPrefix env(root.filePath(QStringLiteral("models")));
  OCRSettingsDialog settings;
  REQUIRE(settings.language() == QStringLiteral("eng"));
  OCRDialog ocr;
  ocr.setParameters(settings.tessdataDir(), settings.language());
  REQUIRE(ocr.init(makeImage(64, 64), makeImage(64, 64)));

  OCRDialog wrong;
  wrong.setParameters(dir.path(), settings.language());
  REQUIRE_FALSE(wrong.init(makeImage(64, 64), makeImage(64, 64)));
}

/*
  A run of OCRDialog that found no symbol kept the letter of the previous
  run, whose rectangle was then taken in the new image: out of it, OpenCV
  threw. It kept its alphabet too, read out of the new symbols (an assert
  in Debug). And the view of an empty letter was made from empty images,
  which only the Debug build of OpenCV asserts on (the black square above
  has no symbol for tesseract 5.5).
*/
TEST_CASE("OCRDialog on a page without symbol after a page with symbols")
{
  const QString eng = QStringLiteral(TESSDATA_TEST_DIR "/eng.traineddata");
  if (!QFileInfo::exists(eng)) {
    SKIP("no " << eng.toStdString());
  }
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  REQUIRE(QFile::copy(eng, QDir(dir.path()).filePath(QStringLiteral("eng.traineddata"))));

  QImage text(600, 160, QImage::Format_RGB32);
  text.fill(Qt::white);
  {
    QPainter painter(&text);
    QFont font = painter.font();
    font.setPixelSize(64);
    painter.setFont(font);
    painter.setPen(Qt::black);
    painter.drawText(20, 110, QStringLiteral("Hello OCR"));
  }
  QImage blank(64, 64, QImage::Format_RGB32);
  blank.fill(Qt::white);

  OCRDialog ocr;
  ocr.setParameters(dir.path(), QStringLiteral("eng"));
  REQUIRE(ocr.init(text, text));
  if (!ocr.hasSymbols()) {
    SKIP("tesseract found no symbol in the text (no font?)");
  }
  REQUIRE(ocr.init(blank, blank));
  REQUIRE_FALSE(ocr.hasSymbols());
}

int
main(int argc, char *argv[])
{
  QApplication app(argc, argv);

  return Catch::Session().run(argc, argv);
}
