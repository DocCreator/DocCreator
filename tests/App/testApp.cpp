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
#include <chrono>
#include <cmath>
#include <functional>
#include <set>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFontDatabase>
#include <QGraphicsScene>
#include <QGraphicsSceneMouseEvent>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QMessageBox>
#include <QPointer>
#include <QLabel>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListView>
#include <QPainter>
#include <QPushButton>
#include <QSet>
#include <QSlider>
#include <QSpinBox>

#include "Assistant.hpp"
#include "Degradations/BleedThroughQ.hpp"
#include "Degradations/BleedThroughParametersDialog.hpp"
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
#include "Document/GraphicsTextBlockItem.hpp"
#include "FontGenerator/BackgroundReconstructionDialog.hpp"
#include "FontGenerator/BinarizationDialog.hpp"
#include "FontGenerator/Binarization.hpp"
#include "FontGenerator/StructureDialog.hpp"
#include "FontGenerator/FontDocumentGenerator.hpp"
#include "FontGenerator/OCRDialog.hpp"
#include "FontGenerator/OCRSettingsDialog.hpp"
#include "FontGenerator/StructureDetection.hpp"
#include "context/appcontext.h"
#include "context/backgroundcontext.h"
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
#include "VirtualKeyboard/CharacterButtonView.hpp"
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

namespace {

  /*
    A document with a text block whose paragraph has a style of the font
    @a fontName, with a controller and its views.
  */
  struct StyledTextBlock
  {
    explicit StyledTextBlock(const QString &fontName)
    {
      doc.add(new Doc::Page(&doc));
      view.setGraphicView(&graphic);
      controller.addTextBlock(10, 10, 200, 80);
      style = new Doc::DocStyle(fontName, fontName);
      doc.addStyle(style);
      doc.add(new Doc::DocParagraph(&doc));
      block = doc.currentPage()->getTextBlocks().first();
      block->changeStyle(style);
      REQUIRE(block->getStyle() == style);
      view.drawElement(&doc, true);
    }

    Doc::Document doc;
    DocumentController controller{ &doc };
    DocumentView view{ &controller };
    GraphicView graphic{ &controller, &view };
    Doc::DocStyle *style = nullptr;
    Doc::DocTextBlock *block = nullptr;
  };

} //namespace

TEST_CASE("The text offset and a click in a text block without a font loaded")
{
  //B: the name of the current font was read where no font may be loaded:
  // getCurrentFont() was null, and dereferenced
  Context::FontContext *fonts = Context::FontContext::instance();
  fonts->clear();
  REQUIRE(fonts->getCurrentFont() == nullptr);
  StyledTextBlock t(QStringLiteral("notLoaded"));

  SECTION("DocumentController::setOffset")
  {
    t.doc.currentPage()->setCurrentBlock(t.block);
    REQUIRE_NOTHROW(t.controller.setOffset(0));
    REQUIRE(t.block->offset() == 0);
    REQUIRE(fonts->getCurrentFont() == nullptr); //not loaded: none chosen
  }

  SECTION("GraphicsTextBlockItem::mouseReleaseEvent")
  {
    QGraphicsScene *scene = t.graphic.scene();
    REQUIRE(scene != nullptr);
    GraphicsTextBlockItem *item = nullptr;
    for (QGraphicsItem *i : scene->items())
      if (auto textItem = dynamic_cast<GraphicsTextBlockItem *>(i))
        item = textItem;
    REQUIRE(item != nullptr);
    const QPointF inside = item->boundingRect().center();
    for (const QEvent::Type type : { QEvent::GraphicsSceneMousePress,
                                     QEvent::GraphicsSceneMouseRelease }) {
      QGraphicsSceneMouseEvent event(type);
      event.setButton(Qt::LeftButton);
      event.setButtons(type == QEvent::GraphicsSceneMousePress ? Qt::LeftButton : Qt::NoButton);
      event.setPos(inside);
      event.setScenePos(item->mapToScene(inside));
      scene->sendEvent(item, &event);
    }
    REQUIRE(fonts->getCurrentFont() == nullptr);
  }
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

TEST_CASE("The virtual keyboard types the character of the key, whatever its mode")
{
  //B: the button of the key was clicked, which typed its character in the
  // mode of the keyboard, set by Shift only: with Caps Lock, "A" typed "a"
  Doc::Document doc;
  doc.add(new Doc::Page(&doc));
  DocumentController controller(&doc);
  DocumentView view(&controller);
  GraphicView graphic(&controller, &view);
  view.setGraphicView(&graphic);
  controller.addTextBlock(10, 10, 200, 50);

  Context::FontContext *fonts = Context::FontContext::instance();
  fonts->clear();
  auto font = new Models::Font(QStringLiteral("caseFont"));
  font->addCharacter(QStringLiteral("a"), new Models::CharacterData(makeImage(6, 10), 0));
  font->addCharacter(QStringLiteral("A"), new Models::CharacterData(makeImage(6, 12), 1));
  REQUIRE(fonts->addFont(font));
  fonts->setCurrentFont(QStringLiteral("caseFont"));

  KeyboardView keyboard;
  keyboard.setDocumentController(&controller);
  //it types in the active controller, which is given back, even on a
  //failure: a later test would use the controller destroyed here
  struct ActiveController
  {
    explicit ActiveController(Mvc::IController *c)
      : previous(Context::AppContext::instance()->getActiveController())
    {
      Context::AppContext::instance()->setActiveController(c);
    }
    ~ActiveController() { Context::AppContext::instance()->setActiveController(previous); }
    Mvc::IController *const previous;
  } active(&controller);
  auto button = new CharacterButtonView(&keyboard);
  button->addModeCharacter(LowerCase, 'a');
  button->addModeCharacter(UpperCase, 'A');
  keyboard.addCharButtonView(button);
  //each key gives the character of the font of the same code
  button->addKeyboardCodesMapToFontCodesValues('a', 'a');
  button->addKeyboardCodesMapToFontCodesValues('A', 'A');

  const auto typed = [&doc] {
    QString text;
    for (Doc::DocParagraph *paragraph : doc.currentPage()->getTextBlocks().first()->getParagraphs())
      for (Doc::DocString *string : paragraph->getStrings())
        for (Doc::DocCharacter *character : string->getCharacters())
          if (character->getDisplay() != QLatin1String("\n")) //of the paragraph
            text += character->getDisplay();
    return text;
  };
  //Caps Lock: the key A, no Shift, and the text "A"
  QKeyEvent capsA(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, QStringLiteral("A"));
  QCoreApplication::sendEvent(&keyboard, &capsA);
  QKeyEvent a(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
  QCoreApplication::sendEvent(&keyboard, &a);
  const QString text = typed();
  fonts->clear();
  REQUIRE(text.toStdString() == "Aa");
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

namespace {

  //The wizard, with the protected members the tests call
  struct TestAssistant : public Assistant
  {
    using Assistant::Assistant;
    using Assistant::readGenerationParameters;
    //the previews
    using Assistant::BleedThrough_nbIterationsMaxChanged;
    using Assistant::BleedThrough_nbIterationsMinChanged;
    using Assistant::Blur_CheckedPattern1;
    using Assistant::Blur_CheckedPattern2;
    using Assistant::Blur_CheckedPattern3;
    using Assistant::Blur_CheckedPattern4;
    using Assistant::Blur_CheckedPattern5;
    using Assistant::Blur_CheckedPattern6;
    using Assistant::Blur_PageChanged;
    using Assistant::Hole_updatePreview;
    using Assistant::Phantom_OptionCheckedPhant;
    using Assistant::Shadow_setPreview;
    using Assistant::Shadow_setupGUIImages;
    //the generation
    using Assistant::Hole_parameters;
    using Assistant::do_ElasticDeformation;
    using Assistant::do_Noise;
    using Assistant::do_hole;
    using Assistant::nbWriteErrors;
    //the pages
    using Assistant::initializePage;

    //@return the id of the page of object name @a name, or -1
    int pageId(const QString &name) const
    {
      for (const int id : pageIds())
        if (page(id)->objectName() == name)
          return id;
      return -1;
    }
  };

  /*
    A configuration of its own in @a dir, with an empty meshes folder.
    @a owner deletes the settings: it must be declared after @a dir, so
    that they are deleted before the directory (deleted after it, they
    would make it again, to be written there).
  */
  void
  initializeTestSettings(const QTemporaryDir &dir, QObject &owner)
  {
    REQUIRE(dir.isValid());
    Core::ConfigurationManager::initialize(QDir(dir.path()).filePath(QStringLiteral("test.ini")), &owner);
    Core::ConfigurationManager::set(AppConfigMainGroup, AppConfigMeshFolderKey, dir.path());
  }

  //Writes @a n images of @a size in the new folder @a name of @a dir
  QString
  makeImageFolder(const QTemporaryDir &dir, const QString &name, int n,
                  QSize size = QSize(120, 90))
  {
    const QString folder = QDir(dir.path()).filePath(name);
    REQUIRE(QDir().mkpath(folder));
    for (int i = 0; i < n; ++i) {
      QImage img(size, QImage::Format_RGB32);
      img.fill(qRgb(40 * i, 200, 255 - 40 * i));
      REQUIRE(img.save(QDir(folder).filePath(QStringLiteral("img%1.png").arg(i))));
    }
    return folder;
  }

} //namespace

TEST_CASE("The wizard gives the elastic deformations the border chosen")
{
  //B: "Reflect101" gave the border "Reflect", in both combo boxes
  QTemporaryDir dir;
  QObject settingsOwner;
  initializeTestSettings(dir, settingsOwner);
  TestAssistant assistant(nullptr);
  using Border = dc::ElasticDeformation::BorderReplication;
  const std::vector<std::pair<QString, Border>> expected = {
    { QStringLiteral("Black"), Border::BLACK },
    { QStringLiteral("Replicate"), Border::REPLICATE },
    { QStringLiteral("Reflect"), Border::REFLECT },
    { QStringLiteral("Wrap"), Border::WRAP },
    { QStringLiteral("Reflect101"), Border::REFLECT101 }
  };
  for (const char *name : { "BorderElasticDeformation1CB", "BorderElasticDeformation2CB" }) {
    auto combo = assistant.findChild<QComboBox *>(QString::fromLatin1(name));
    REQUIRE(combo != nullptr);
    REQUIRE(combo->count() == static_cast<int>(expected.size()));
    for (const auto &e : expected) {
      INFO(name << " " << e.first.toStdString());
      const int index = combo->findText(e.first);
      REQUIRE(index >= 0);
      combo->setCurrentIndex(index);
      const GenerationParameters p = assistant.readGenerationParameters();
      const Border b = (QByteArray(name) == "BorderElasticDeformation1CB") ? p.elastic1BorderMode : p.elastic2BorderMode;
      REQUIRE(b == e.second);
    }
  }
}

TEST_CASE("The wizard's character and bleed-through sliders give what they show")
{
  //B: the character slider showed 2, its label 1, and the generation used
  // 1; the bleed-through sliders went down to 0 iterations
  QTemporaryDir dir;
  QObject settingsOwner;
  initializeTestSettings(dir, settingsOwner);
  const QString images = makeImageFolder(dir, QStringLiteral("images"), 2);
  TestAssistant assistant(nullptr);
  //the images of the previews, as the wizard has them on these pages
  auto button = assistant.findChild<QPushButton *>(QStringLiteral("btnChooseInputImageDir"));
  REQUIRE(button != nullptr);
  chooseFolder(button, images);

  const auto params = [&assistant](const QString &name) {
    const GenerationParameters p = assistant.readGenerationParameters();
    if (name == QLatin1String("CharMin")) return p.charMin;
    if (name == QLatin1String("CharMax")) return p.charMax;
    if (name == QLatin1String("BleedMin")) return p.bleedMin;
    return p.bleedMax;
  };
  for (const QString name : { QStringLiteral("CharMin"), QStringLiteral("CharMax"),
                              QStringLiteral("BleedMin"), QStringLiteral("BleedMax") }) {
    INFO(name.toStdString());
    auto slider = assistant.findChild<QSlider *>(name);
    auto label = assistant.findChild<QLabel *>(name + QStringLiteral("Value"));
    REQUIRE(slider != nullptr);
    REQUIRE(label != nullptr);
    REQUIRE(slider->minimum() >= 1);
    //as built
    REQUIRE(label->text().toStdString() == std::to_string(slider->value()));
    REQUIRE(params(name) == slider->value());
    //at both ends
    for (const int v : { slider->minimum(), slider->maximum() }) {
      slider->setValue(v);
      REQUIRE(label->text().toStdString() == std::to_string(v));
      REQUIRE(params(name) == v);
    }
  }
}

TEST_CASE("The wizard unchecks the bleed-through without a verso")
{
  //B: the box was disabled with fewer than two input images, but stayed
  // checked, and the generation took the image as its own verso
  QTemporaryDir dir;
  QObject settingsOwner;
  initializeTestSettings(dir, settingsOwner);
  const QString two = makeImageFolder(dir, QStringLiteral("two"), 2);
  const QString one = makeImageFolder(dir, QStringLiteral("one"), 1);
  TestAssistant assistant(nullptr);
  auto button = assistant.findChild<QPushButton *>(QStringLiteral("btnChooseInputImageDir"));
  auto check = assistant.findChild<QCheckBox *>(QStringLiteral("CheckBleed"));
  REQUIRE(button != nullptr);
  REQUIRE(check != nullptr);

  chooseFolder(button, two);
  REQUIRE(check->isEnabled());
  check->setChecked(true);
  REQUIRE(assistant.readGenerationParameters().bleedEnable);

  chooseFolder(button, one);
  REQUIRE_FALSE(check->isEnabled());
  REQUIRE_FALSE(check->isChecked());
  REQUIRE_FALSE(assistant.readGenerationParameters().bleedEnable);

  //two images again: it can be checked again
  chooseFolder(button, two);
  REQUIRE(check->isEnabled());
}

TEST_CASE("The wizard's previews without an image that can be read")
{
  //B: the previews of the blur, holes, shadow, phantom characters and
  // bleed-through were computed from a null image when no input image
  // could be read: the degradations threw through the slots, which
  // terminated the program (or the hole scales were infinite)
  QTemporaryDir dir;
  QObject settingsOwner;
  initializeTestSettings(dir, settingsOwner);
  const QString folder = QDir(dir.path()).filePath(QStringLiteral("unreadable"));
  REQUIRE(QDir().mkpath(folder));
  for (const char *name : { "a.png", "b.png" }) {
    QFile file(QDir(folder).filePath(QString::fromLatin1(name)));
    REQUIRE(file.open(QFile::WriteOnly));
    file.write("not an image");
  }
  //a box (a degradation that failed) is closed, and said below, so that
  //it does not wait
  QStringList boxes;
  QTimer closer;
  QObject::connect(&closer, &QTimer::timeout, [&boxes] {
    if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
      boxes << box->text();
      box->close();
    }
  });
  closer.start(50);

  TestAssistant assistant(nullptr);
  auto button = assistant.findChild<QPushButton *>(QStringLiteral("btnChooseInputImageDir"));
  REQUIRE(button != nullptr);
  chooseFolder(button, folder);

  REQUIRE_NOTHROW(assistant.Shadow_setupGUIImages());
  for (const dc::ShadowBinding::Border border : { dc::ShadowBinding::Border::TOP,
                                                  dc::ShadowBinding::Border::RIGHT,
                                                  dc::ShadowBinding::Border::BOTTOM,
                                                  dc::ShadowBinding::Border::LEFT }) {
    REQUIRE_NOTHROW(assistant.Shadow_setPreview(border));
  }
  REQUIRE_NOTHROW(assistant.Phantom_OptionCheckedPhant());
  REQUIRE_NOTHROW(assistant.BleedThrough_nbIterationsMinChanged());
  REQUIRE_NOTHROW(assistant.BleedThrough_nbIterationsMaxChanged());
  auto blurPage = assistant.findChild<QCheckBox *>(QStringLiteral("BlurPage"));
  REQUIRE(blurPage != nullptr);
  blurPage->setChecked(true);
  REQUIRE_NOTHROW(assistant.Blur_PageChanged());
  for (int i = 1; i <= 6; ++i) {
    auto pattern = assistant.findChild<QCheckBox *>(QStringLiteral("CheckPattern%1").arg(i));
    REQUIRE(pattern != nullptr);
    pattern->setChecked(true); //no signal: clicked() makes the preview
  }
  REQUIRE_NOTHROW(assistant.Blur_CheckedPattern1());
  REQUIRE_NOTHROW(assistant.Blur_CheckedPattern2());
  REQUIRE_NOTHROW(assistant.Blur_CheckedPattern3());
  REQUIRE_NOTHROW(assistant.Blur_CheckedPattern4());
  REQUIRE_NOTHROW(assistant.Blur_CheckedPattern5());
  REQUIRE_NOTHROW(assistant.Blur_CheckedPattern6());
  REQUIRE_NOTHROW(assistant.Hole_updatePreview());
  closer.stop();
  //no degradation failed: none was tried
  INFO(boxes.join(QStringLiteral(" | ")).toStdString());
  REQUIRE(boxes.isEmpty());
}

TEST_CASE("The wizard's generation makes the holes of its parameters")
{
  //B: the worker thread read the hole types, sizes and patterns from the
  // wizard, which the GUI thread changes: it reads those of the parameters
  // read before
  QTemporaryDir dir;
  QObject settingsOwner;
  initializeTestSettings(dir, settingsOwner);
  TestAssistant assistant(nullptr);
  //the wizard has no hole selected
  const HoleParameters gui = assistant.Hole_parameters();
  REQUIRE_FALSE(gui.center);
  REQUIRE_FALSE(gui.corner);
  REQUIRE_FALSE(gui.border);

  GenerationParameters p;
  p.outputDir = QDir(dir.path()).filePath(QStringLiteral("out")) + QLatin1Char('/');
  REQUIRE(QDir().mkpath(p.outputDir));
  p.holeEnable = true;
  p.holeNumDraws = 6;
  p.holeColor = Qt::black;
  HoleParameters &h = p.holeParameters;
  h.center = true;
  h.centerMin = 1;
  h.centerMax = 2;
  h.centerSizes[0] = h.centerSizes[1] = h.centerSizes[2] = true;
  //the patterns that fit in the page: a bigger one can show only the
  //paper around its hole
  QImage recto(600, 600, QImage::Format_RGB32);
  recto.fill(Qt::white);
  const QDir patterns(QStringLiteral(DATA_TEST_DIR "/Image/holePatterns/centerHoles"));
  for (const QString &name : patterns.entryList({ QStringLiteral("*.png") }, QDir::Files)) {
    const QSize size = QImage(patterns.absoluteFilePath(name)).size();
    if (size.width() <= recto.width() / 2 && size.height() <= recto.height() / 2)
      h.centerPatterns << patterns.absoluteFilePath(name);
  }
  REQUIRE(h.centerPatterns.size() >= 3); //one per size, at least
  assistant.do_hole(p, QStringLiteral("page_"), recto);
  REQUIRE(assistant.nbWriteErrors() == 0);

  const QStringList written =
    QDir(p.outputDir).entryList({ QStringLiteral("page_Hole_*.png") }, QDir::Files);
  REQUIRE(written.size() == p.holeNumDraws);
  /*
    A hole shows the black behind. A center hole is not always seen: the
    top left corner of its pattern is drawn anywhere in the page (cf
    dc::HoleDegradation::getRandomPosition()), up to its last column or
    row, which puts most of the hole out of it (a few percent of the draws
    with these patterns). Most images have one.
  */
  int numWithHole = 0;
  for (const QString &name : written) {
    INFO(name.toStdString());
    const QImage img(QDir(p.outputDir).filePath(name));
    REQUIRE(img.size() == recto.size());
    int numDark = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        numDark += (qGray(img.pixel(x, y)) < 128);
    numWithHole += (numDark > 0);
  }
  REQUIRE(numWithHole >= p.holeNumDraws / 2);
}

TEST_CASE("The wizard counts the XML files it could not write")
{
  //B: the XML files of the noise and of the elastic deformations were
  // written without counting their failures: the generation said every
  // file was written
  QTemporaryDir dir;
  QObject settingsOwner;
  initializeTestSettings(dir, settingsOwner);
  TestAssistant assistant(nullptr);
  GenerationParameters p;
  p.outputDir = QDir(dir.path()).filePath(QStringLiteral("out")) + QLatin1Char('/');
  REQUIRE(QDir().mkpath(p.outputDir));
  //directories where the XML files go: they cannot be written, the images can
  for (const char *name : { "page_Noise_Gaussian_0.xml", "page_ElasticDeformation_1_0.xml" })
    REQUIRE(QDir().mkpath(p.outputDir + QLatin1String(name)));
  QImage recto(120, 90, QImage::Format_RGB32);
  recto.fill(qRgb(200, 200, 200));

  p.noiseNumDraws = 1;
  p.noiseGaussianEnable = true;
  p.noiseGaussianStdDevMin = p.noiseGaussianStdDevMax = 10.f;
  assistant.do_Noise(p, QStringLiteral("page_"), recto);
  REQUIRE(QFile::exists(p.outputDir + QStringLiteral("page_Noise_Gaussian_0.png")));
  REQUIRE(assistant.nbWriteErrors() == 1);

  p.elasticNumDraws = 1;
  p.elastic1Enable = true;
  p.elastic1AlphaMin = p.elastic1AlphaMax = 2.f;
  p.elastic1SigmaMin = p.elastic1SigmaMax = 0.08f;
  assistant.do_ElasticDeformation(p, QStringLiteral("page_"), recto);
  REQUIRE(QFile::exists(p.outputDir + QStringLiteral("page_ElasticDeformation_1_0.png")));
  REQUIRE(assistant.nbWriteErrors() == 2);
}

TEST_CASE("The wizard's two background pages have their own backgrounds")
{
  //B: the classic and the forms background pages shared one list, one
  // folder and one selection: choosing the folder of one replaced the list
  // of the other, and the generation took the folder and the choice of the
  // page seen last. A background of the forms page without its blocks file
  // was dropped, said on the standard error only.
  QTemporaryDir dir;
  QObject settingsOwner;
  initializeTestSettings(dir, settingsOwner);
  const QString classic = makeImageFolder(dir, QStringLiteral("classic"), 2);
  const QString forms = makeImageFolder(dir, QStringLiteral("forms"), 3);
  {
    //the blocks of img0.png; img1.png and img2.png have none
    QFile csv(QDir(forms).filePath(QStringLiteral("img0.csv")));
    REQUIRE(csv.open(QFile::WriteOnly | QFile::Text));
    csv.write("# x, y, width, height\n10,20,60,40\n");
  }
  TestAssistant assistant(nullptr);
  auto classicButton = assistant.findChild<QPushButton *>(QStringLiteral("btnChooseBackgroundDir"));
  auto formsButton = assistant.findChild<QPushButton *>(QStringLiteral("btnChooseBackgroundDirForms"));
  auto classicList = assistant.findChild<QListView *>(QStringLiteral("listBackgroundView"));
  auto formsList = assistant.findChild<QListView *>(QStringLiteral("listBackgroundViewForms"));
  auto formsLabel = assistant.findChild<QLabel *>(QStringLiteral("label_nbBackgroundsForms"));
  REQUIRE(classicButton != nullptr);
  REQUIRE(formsButton != nullptr);
  REQUIRE(classicList != nullptr);
  REQUIRE(formsList != nullptr);
  REQUIRE(formsLabel != nullptr);
  const int classicPage = assistant.pageId(QStringLiteral("ChoiceBackgrounds"));
  const int formsPage = assistant.pageId(QStringLiteral("ChoiceBackgroundsForms"));
  REQUIRE(classicPage >= 0);
  REQUIRE(formsPage >= 0);

  chooseFolder(classicButton, classic);
  chooseFolder(formsButton, forms);

  const auto names = [](const QListView *view) {
    QStringList l;
    for (int r = 0; r < view->model()->rowCount(); ++r)
      l << view->model()->index(r, 0).data().toString();
    return l;
  };
  const QStringList img2 = { QStringLiteral("img0.png"), QStringLiteral("img1.png") };
  const QStringList img3 = { QStringLiteral("img0.png"), QStringLiteral("img1.png"), QStringLiteral("img2.png") };
  REQUIRE(names(classicList) == img2);
  REQUIRE(names(formsList) == img3);
  //the two without blocks file are said
  INFO(formsLabel->text().toStdString());
  REQUIRE(formsLabel->text().contains(QStringLiteral("1 selected background image")));
  REQUIRE(formsLabel->text().contains(QStringLiteral("2 without a readable blocks file")));

  //the generation takes the folder of the page entered
  const auto contextFolder = [] {
    return QDir(Context::BackgroundContext::instance()->getPath()).canonicalPath();
  };
  assistant.initializePage(classicPage);
  REQUIRE(contextFolder() == QDir(classic).canonicalPath());
  REQUIRE(names(classicList) == img2);
  assistant.initializePage(formsPage);
  REQUIRE(contextFolder() == QDir(forms).canonicalPath());
  REQUIRE(names(formsList) == img3);
}

TEST_CASE("The wizard's blur kernel sizes are odd, in the range chosen")
{
  //B: an even maximum gave the maximum + 1, above the range
  struct Range { int min, max; std::vector<int> sizes; };
  const std::vector<Range> ranges = {
    { 3, 8, { 3, 5, 7 } },
    { 4, 8, { 5, 7 } },
    { 1, 1, { 1 } },
    { 3, 3, { 3 } },
    //no odd size in the range: the odd size just below
    { 2, 2, { 1 } },
    { 8, 8, { 7 } }
  };
  for (const Range &r : ranges) {
    INFO("[" << r.min << "; " << r.max << "]");
    std::set<int> drawn;
    for (int i = 0; i < 400; ++i) {
      drawn.insert(Assistant::Blur_getKernelSize(r.min, r.max));
    }
    //every odd size of the range, and nothing else
    REQUIRE(drawn == std::set<int>(r.sizes.begin(), r.sizes.end()));
    const int mean = Assistant::Blur_getKernelSizeMean(r.min, r.max);
    REQUIRE(mean % 2 == 1);
    REQUIRE(std::find(r.sizes.begin(), r.sizes.end(), mean) != r.sizes.end());
  }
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

TEST_CASE("The bleed-through dialog previews the verso part facing the recto part")
{
  //B: the part of the verso was taken from the verso as it was, then
  // mirrored: from the other side of the page, and at the scale of the
  // verso, not the recto's. BleedThroughQ::apply() mirrors the verso, then
  // scales it to the recto: the part facing the recto part is there.
  //
  //The recto part is [280; 500[ x [320; 540[ (cf takePart()): in the
  //verso, twice as big and mirrored, it faces [1398; 1838] x [640; 1080].
  //Only that is black.
  QImage recto(1200, 800, QImage::Format_RGB32);
  recto.fill(Qt::white);
  QImage verso(2400, 1600, QImage::Format_RGB32);
  verso.fill(Qt::white);
  {
    QPainter painter(&verso);
    painter.fillRect(QRect(QPoint(1380, 620), QPoint(1860, 1100)), Qt::black);
  }
  BleedThroughParametersDialog dialog;
  dialog.setRectoImage(recto);
  dialog.setVersoImage(verso);
  auto labels = dialog.findChild<QHBoxLayout *>(QStringLiteral("layoutLabels"));
  REQUIRE(labels != nullptr);
  REQUIRE(labels->count() == 3); //recto, verso, result
  auto result = qobject_cast<QLabel *>(labels->itemAt(2)->widget());
  REQUIRE(result != nullptr);
  auto iterations = dialog.findChild<QSpinBox *>(QStringLiteral("nbIterSpinBox"));
  REQUIRE(iterations != nullptr);
  iterations->setValue(iterations->value() + 20);

  const QImage preview = labelImage(result);
  REQUIRE(preview.size() == QSize(220, 220));
  int darkest = 255;
  for (int y = 0; y < preview.height(); ++y)
    for (int x = 0; x < preview.width(); ++x)
      darkest = std::min(darkest, qGray(preview.pixel(x, y)));
  //the verso shows through (234 here): the recto alone, or the white of
  //the verso the preview took before, stays white
  REQUIRE(darkest < 250);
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

TEST_CASE("Applying a transformation to the mesh of the 3D window moves its normals too")
{
  //B: "Apply view transform" moved the vertices, and not the normals: the
  // lighting was wrong, and so were the normals saved with the mesh
  const auto check = [](const Eigen::Matrix4f &mat) {
    //a square in the plane z = 0, facing +z
    Mesh mesh;
    mesh.vertices = { 0, 0, 0,  1, 0, 0,  1, 1, 0,  0, 1, 0 };
    mesh.normals = { 0, 0, 1,  0, 0, 1,  0, 0, 1,  0, 0, 1 };
    mesh.triangles = { 0, 1, 2,  0, 2, 3 };
    REQUIRE(mesh.isValid());
    GLWidget::transformMesh(mesh, mat);

    const auto vertex = [&mesh](uint32_t i) {
      return Eigen::Vector3f(mesh.vertices[3 * i], mesh.vertices[3 * i + 1], mesh.vertices[3 * i + 2]);
    };
    const Eigen::Vector3f face =
      (vertex(1) - vertex(0)).cross(vertex(2) - vertex(0)).normalized();
    REQUIRE(std::abs(face.z()) < 0.99f); //it was turned
    for (uint32_t i = 0; i < mesh.numVertices(); ++i) {
      const Eigen::Vector3f n(mesh.normals[3 * i], mesh.normals[3 * i + 1], mesh.normals[3 * i + 2]);
      INFO("normal " << i << ": " << n.transpose() << ", face: " << face.transpose());
      REQUIRE(std::abs(n.norm() - 1.f) < 1e-5f);
      REQUIRE(n.dot(face) > 0.9999f);
    }
  };

  //a view matrix: a rotation and a translation
  Eigen::Affine3f view = Eigen::Affine3f::Identity();
  view.translate(Eigen::Vector3f(0.5f, -2.f, 3.f));
  view.rotate(Eigen::AngleAxisf(0.7f, Eigen::Vector3f(1, 2, 0.5f).normalized()));
  check(view.matrix());
  //a rotation, then a scale on one axis: the normals are not the image of
  //the old ones by the matrix (the inverse transpose of its linear part)
  Eigen::Affine3f skew = Eigen::Affine3f::Identity();
  skew.scale(Eigen::Vector3f(3.f, 1.f, 1.f));
  skew.rotate(Eigen::AngleAxisf(0.9f, Eigen::Vector3f::UnitY()));
  check(skew.matrix());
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

namespace {

  //@return "Hello OCR" in black on white, big enough for tesseract
  QImage
  makeTextImage()
  {
    QImage text(600, 160, QImage::Format_RGB32);
    text.fill(Qt::white);
    QPainter painter(&text);
    //a font of text: the one of the application can be one the platform
    //does not have, then replaced by any one, a font of symbols as well
    QFont font = painter.font();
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
    font.setPixelSize(64);
    painter.setFont(font);
    painter.setPen(Qt::black);
    painter.drawText(20, 110, QStringLiteral("Hello OCR"));
    return text;
  }

} //namespace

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

  const QImage text = makeTextImage();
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

TEST_CASE("OCRDialog shows a letter without running the slots of its widgets")
{
  /*
    B: updateView() set the spin boxes of the baseline and of the
    binarization, and the "smoothed" box, with their signals on: their
    slots ran updateView() again from the middle of itself, and binarized
    the letter again from the threshold of the spin box (an int: the
    threshold of the letter is not). They only show the values of the
    letter.
  */
  const QString eng = QStringLiteral(TESSDATA_TEST_DIR "/eng.traineddata");
  if (!QFileInfo::exists(eng)) {
    SKIP("no " << eng.toStdString());
  }
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  REQUIRE(QFile::copy(eng, QDir(dir.path()).filePath(QStringLiteral("eng.traineddata"))));

  OCRDialog ocr;
  auto baseline = ocr.findChild<QSpinBox *>(QStringLiteral("baselineSpinBox"));
  auto binarization = ocr.findChild<QSpinBox *>(QStringLiteral("binarizationSpinBox"));
  auto smoothed = ocr.findChild<QCheckBox *>(QStringLiteral("smoothed"));
  REQUIRE(baseline != nullptr);
  REQUIRE(binarization != nullptr);
  REQUIRE(smoothed != nullptr);
  int numSignals = 0;
  QObject::connect(baseline, qOverload<int>(&QSpinBox::valueChanged), [&numSignals] { ++numSignals; });
  QObject::connect(binarization, qOverload<int>(&QSpinBox::valueChanged), [&numSignals] { ++numSignals; });
  QObject::connect(smoothed, &QCheckBox::toggled, [&numSignals] { ++numSignals; });

  ocr.setParameters(dir.path(), QStringLiteral("eng"));
  REQUIRE(ocr.init(makeTextImage(), makeTextImage()));
  if (!ocr.hasSymbols()) {
    SKIP("tesseract found no symbol in the text (no font?)");
  }
  //the values of the first letter are shown...
  REQUIRE(binarization->value() != 0);
  //...and nothing ran because of it
  REQUIRE(numSignals == 0);

  //a change by the user still runs them
  binarization->setValue(binarization->value() + 1);
  REQUIRE(numSignals == 1);
}

/*
  B: buildDocumentWithWholeFont() redrew the document after each character,
  which makes all its items again: a time in the square of the number of
  characters: 210 s for these 1,500 characters (in Release, 5.5 s for
  600), 10 ms now. It is drawn once. The limit leaves room for the slow
  builds.
  B: the pages it replaced were never deleted: the one added here leaked
  (LeakSanitizer, on Linux).
*/
TEST_CASE("The document of a whole font is drawn once")
{
  Doc::Document doc;
  doc.add(new Doc::Page(&doc));
  DocumentController controller(&doc);
  DocumentView view(&controller);
  GraphicView graphic(&controller, &view);
  view.setGraphicView(&graphic);
  Context::FontContext *fonts = Context::FontContext::instance();
  REQUIRE(fonts->getCurrentFont() == nullptr);
  auto font = new Models::Font(QStringLiteral("wholeFont"));
  int id = 0;
  for (int c = 0; c < 60; ++c)
    for (int i = 0; i < 25; ++i)
      font->addCharacter(QString(QChar(0x41 + c)), new Models::CharacterData(makeImage(8, 12), id++));
  REQUIRE(fonts->addFont(font));
  fonts->setCurrentFont(QStringLiteral("wholeFont"));

  const auto start = std::chrono::steady_clock::now();
  buildDocumentWithWholeFont(&controller);
  const double seconds =
    std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

  int numCharacters = 0;
  for (Doc::DocTextBlock *block : doc.currentPage()->getTextBlocks())
    for (Doc::DocParagraph *paragraph : block->getParagraphs())
      for (Doc::DocString *string : paragraph->getStrings())
        for (Doc::DocCharacter *character : string->getCharacters())
          numCharacters += (character->getDisplay() != QLatin1String("\n"));
  fonts->clear();
  REQUIRE(numCharacters == id); //every instance of every character
  INFO("built in " << seconds << " s");
  REQUIRE(seconds < 5.);
}

TEST_CASE("StructureDialog::loremIpsum fills the blocks with the current font")
{
  //B: the current font was only asserted: null when no font is loaded
  Context::FontContext *fonts = Context::FontContext::instance();
  fonts->clear();
  Doc::Document doc;
  doc.add(new Doc::Page(&doc));
  DocumentController controller(&doc);
  DocumentView view(&controller);
  GraphicView graphic(&controller, &view);
  view.setGraphicView(&graphic);
  //a page with a block of text: black lines on white
  QImage page(400, 300, QImage::Format_RGB32);
  page.fill(Qt::white);
  {
    QPainter painter(&page);
    for (int y = 60; y < 240; y += 20)
      for (int x = 60; x < 340; x += 14)
        painter.fillRect(x, y, 9, 12, Qt::black);
  }
  StructureDialog dialog(&controller);
  dialog.init(page, page, page);
  REQUIRE_FALSE(dialog.getBlocks().empty());

  //no font: nothing is added
  REQUIRE_NOTHROW(dialog.loremIpsum());
  REQUIRE(doc.currentPage()->getTextBlocks().isEmpty());

  //a font of the letters of the text (Lipsum4Qt::Lipsum)
  auto font = new Models::Font(QStringLiteral("lorem"));
  int id = 0;
  QSet<QChar> letters;
  for (const QChar c : QStringLiteral("Lorem ipsum dolor sit amet, consectetur adipiscing elit."))
    letters.insert(c);
  for (const QChar c : letters)
    font->addCharacter(QString(c), new Models::CharacterData(makeImage(6, 10), id++));
  REQUIRE(fonts->addFont(font));
  fonts->setCurrentFont(QStringLiteral("lorem"));
  dialog.loremIpsum();
  const QList<Doc::DocTextBlock *> blocks = doc.currentPage()->getTextBlocks();
  REQUIRE(static_cast<size_t>(blocks.size()) == dialog.getBlocks().size());
  int numCharacters = 0;
  for (Doc::DocTextBlock *block : blocks)
    for (Doc::DocParagraph *paragraph : block->getParagraphs())
      for (Doc::DocString *string : paragraph->getStrings())
        numCharacters += string->getCharacters().size();
  fonts->clear();
  REQUIRE(numCharacters > 0);
}

TEST_CASE("The sliders of the font extraction")
{
  /*
    B: each slider of the binarization processed the whole page (with its
    morphology), and the one of the structure detected its blocks, at every
    value it went through while it was dragged. The value is taken when it
    is released (or at once with the keyboard or the wheel).
    (No image is given here: a released slider processed an empty one,
    and OpenCV threw through the slot.)
  */
  const auto takesValueOnRelease = [](QSlider *slider) {
    REQUIRE(slider != nullptr);
    INFO(slider->objectName().toStdString());
    REQUIRE_FALSE(slider->hasTracking());
    const int before = slider->value();
    const int target = (before == slider->maximum()) ? slider->minimum() : slider->maximum();
    slider->setSliderDown(true); //dragged
    slider->setSliderPosition(target);
    REQUIRE(slider->value() == before);
    slider->setSliderDown(false); //released
    REQUIRE(slider->value() == target);
  };
  {
    BinarizationDialog dialog;
    for (const char *name : { "windowSlider", "kernelSlider", "backgroundSilder", "enhancementSlider" })
      takesValueOnRelease(dialog.findChild<QSlider *>(QString::fromLatin1(name)));
  }
  {
    Doc::Document doc;
    doc.add(new Doc::Page(&doc));
    DocumentController controller(&doc);
    StructureDialog dialog(&controller);
    takesValueOnRelease(dialog.findChild<QSlider *>(QStringLiteral("horizontalSlider")));
  }

  //B: the slider of the background reconstruction was not connected: it
  // changed nothing
  BackgroundReconstructionDialog dialog;
  auto slider = dialog.findChild<QSlider *>(QStringLiteral("slider"));
  REQUIRE(slider != nullptr);
  const QImage page = makeImage(120, 90);
  dialog.setOriginalImage(page);
  dialog.setBinarizedImage(page);
  for (const int v : { slider->minimum(), slider->maximum(), (slider->minimum() + slider->maximum()) / 2 }) {
    slider->setValue(v);
    REQUIRE(dialog.getMaxTextArea() == v * 0.01f);
    REQUIRE_FALSE(dialog.getResultImage().isNull());
  }
}

int
main(int argc, char *argv[])
{
  QApplication app(argc, argv);

  return Catch::Session().run(argc, argv);
}
