#include "HoleDegradationDialog.hpp"
#include "ui_HoleDegradationDialog.h"
#include "HoleDegradationQ.hpp"

#include <algorithm> //clamp
#include <cassert>
#include <ctime> //time

#include <QColorDialog>
#include <QDir>
#include <QFileDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QSignalBlocker>

#include "appconstants.h"
#include "core/configurationmanager.h"

#include "Utils/Guarded.hpp"
#include "Utils/ImageUtils.hpp"
#include "Utils/convertor.h"

#include <iostream> //DEBUG

static const int IMG_WIDTH =
  180; //Size of image displayed in dialog (origin & result)
static const int IMG_HEIGHT = 300;
static const int ZOOM_WIDTH = 200; //Size of the zoom image
static const int ZOOM_HEIGHT = 200;

static const int DEFAULT_WIDTH = 5; //default with of the shadow in the hole

/*
  The shadow multiplies the edge of the hole by a factor in [0; 1], the
  closer to 0 the darker (cf dc::HoleDegradation::addHole()). The slider, in
  [0; 100], is how dark the shadow is.

  B: the raw value of the slider (-50000, in [-100000; -13000]) was used as
  the factor, and then -value*0.1 (in [1300; 10000]) once it was moved: the
  edge was saturated to black, or to white, and never shadowed.
*/
static float
shadowFactor(int intensitySliderValue)
{
  return 1.f - std::clamp(intensitySliderValue, 0, 100) / 100.f;
}

static const int NB_TRY_MAX =
  20; //Define how many try we make before give up when we try to generate a random hole and when we don't find any place (to prevent of to big pattern for example)

static const int MARGIN =
  50; //Default margin that define the minimum length that the hole has to have in image (it can be a little outside, but has to at least have a number of pixel equal to margin)

QString
HoleDegradationDialog::getHolePatternsPath()
{
  return Core::ConfigurationManager::get(AppConfigMainGroup,
                                         AppConfigHolePatternsFolderKey)
    .toString();
}

QString
HoleDegradationDialog::getCenterHolePatternsPath()
{
  return QDir(HoleDegradationDialog::getHolePatternsPath())
    .absoluteFilePath(QStringLiteral("centerHoles"));
}

QString
HoleDegradationDialog::getBorderHolePatternsPath()
{
  return QDir(HoleDegradationDialog::getHolePatternsPath())
    .absoluteFilePath(QStringLiteral("borderHoles"));
}

QString
HoleDegradationDialog::getCornerHolePatternsPath()
{
  return QDir(HoleDegradationDialog::getHolePatternsPath())
    .absoluteFilePath(QStringLiteral("cornerHoles"));
}

/*
  Get list of the image files in directory @a dirName (by their extension).
*/
QStringList
HoleDegradationDialog::getDirectoryList(const QString &dirName)
{
  //B: the first two entries were dropped, taken to be "." and "..": a file
  // whose name sorts before "." (#1.png, -a.png) was dropped instead, and
  // ".." kept, and later loaded as an image
  //B: any file was listed (a README, a .DS_Store), and loaded as an image:
  // the null image made the degradation throw
  return QDir(dirName).entryList(
    getReadImageFilterList(), QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
}

HoleDegradationDialog::HoleDegradationDialog(QWidget *parent)
  : QDialog(parent)
  , ui(new Ui::HoleDegradationDialog)
  , _originalLabel(nullptr)
  , _resultLabel(nullptr)
{
  ui->setupUi(this);
  //B: the labels were set in setupGUIImages() only, after updateSliders()
  // in setOriginalImage(): on a page smaller than the pattern, a slider
  // value was clamped, and its slot drew into the null _resultLabel
  _originalLabel = ui->originalLabel;
  _resultLabel = ui->resultLabel;
  _color = QColor(0, 0, 0, 255); //Default color : Black and no transparent
  ui->colorLabel->setStyleSheet(
    QStringLiteral("QLabel { background-color: rgba(0, 0, 0, "
                   "255); }")); //initialise also the label in dialog
  _pageBelow = QImage();
  _pattern = 0;
  _patternImg = QImage(QDir(getCenterHolePatternsPath())
                         .absoluteFilePath(QStringLiteral("pattern1.png")));
  _horizontal = ui->horizontalSlider->value();
  _vertical = ui->verticalSlider->value();
  _size = ui->sizeSlider->value();
  _type = static_cast<dc::HoleDegradation::HoleType>( ui->typeComboBox->currentIndex() );
  _side = dc::HoleDegradation::HoleSide::BORDER_TOP;
  _width = 0;
  _intensity = shadowFactor(ui->intensitySlider->value());
  _holes = QList<Hole>();
  ui->borderGroupBox->setVisible(false);
  ui->cornerGroupBox->setVisible(false);

  //QString dirName = getCenterHolePatternsPath();

  _patterns = getDirectoryList(getCenterHolePatternsPath());

  hideAdvancedOptions();

  connect(ui->horizontalSlider,
          SIGNAL(valueChanged(int)),
          this,
          SLOT(horizontalChanged(int)));
  connect(ui->verticalSlider,
          SIGNAL(valueChanged(int)),
          this,
          SLOT(verticalChanged(int)));
  connect(
    ui->sizeSlider, SIGNAL(valueChanged(int)), this, SLOT(sizeChanged(int)));
  connect(
    ui->widthSlider, SIGNAL(valueChanged(int)), this, SLOT(widthChanged(int)));
  connect(ui->intensitySlider,
          SIGNAL(valueChanged(int)),
          this,
          SLOT(intensityChanged(int)));
  connect(ui->typeComboBox,
          SIGNAL(currentIndexChanged(int)),
          this,
          SLOT(typeChanged(int)));
  connect(ui->browseButton, SIGNAL(clicked()), this, SLOT(choosePageBelow()));
  connect(ui->shadowCheckBox, SIGNAL(clicked()), this, SLOT(chooseShadow()));
  connect(
    ui->belowLineEdit, SIGNAL(editingFinished()), this, SLOT(belowChanged()));
  connect(
    ui->transparencyButton, SIGNAL(clicked()), this, SLOT(setTransparent()));
  connect(ui->colorButton, SIGNAL(clicked()), this, SLOT(chooseColor()));
  connect(ui->advancedOptionsLink,
          SIGNAL(linkActivated(QString)),
          this,
          SLOT(advancedOptionsClicked()));
  connect(ui->previousButton, SIGNAL(clicked()), this, SLOT(previousClicked()));
  connect(ui->nextButton, SIGNAL(clicked()), this, SLOT(nextClicked()));
  connect(ui->topButton, SIGNAL(clicked()), this, SLOT(borderButtonClicked()));
  connect(
    ui->bottomButton, SIGNAL(clicked()), this, SLOT(borderButtonClicked()));
  connect(
    ui->rightButton, SIGNAL(clicked()), this, SLOT(borderButtonClicked()));
  connect(ui->leftButton, SIGNAL(clicked()), this, SLOT(borderButtonClicked()));
  connect(
    ui->topLeftButton, SIGNAL(clicked()), this, SLOT(cornerButtonClicked()));
  connect(
    ui->topRightButton, SIGNAL(clicked()), this, SLOT(cornerButtonClicked()));
  connect(
    ui->bottomLeftButton, SIGNAL(clicked()), this, SLOT(cornerButtonClicked()));
  connect(ui->bottomRightButton,
          SIGNAL(clicked()),
          this,
          SLOT(cornerButtonClicked()));
  connect(ui->applyButton, SIGNAL(clicked()), this, SLOT(setHole()));
  connect(ui->randomButton, SIGNAL(clicked()), this, SLOT(generateHoles()));
  connect(ui->removeButton, SIGNAL(clicked()), this, SLOT(removeHole()));
}

HoleDegradationDialog::~HoleDegradationDialog()
{
  delete ui;
}

void
HoleDegradationDialog::previousClicked()
{
  --_pattern;

  if (_pattern < 0)
    _pattern = _patterns.size() - 1;

  updatePatterns();
}

void
HoleDegradationDialog::nextClicked()
{
  ++_pattern;

  if (_pattern > _patterns.size() - 1)
    _pattern = 0;

  updatePatterns();
}

void
HoleDegradationDialog::updatePatterns()
{
  if (_pattern < 0) { //happens when no pattern was loaded
    return;
  }

  QString path;

  if (_type == dc::HoleDegradation::HoleType::CENTER) {
    path = getCenterHolePatternsPath();
  }
  else if (_type == dc::HoleDegradation::HoleType::BORDER) {
    path = getBorderHolePatternsPath();
  }
  else if (_type == dc::HoleDegradation::HoleType::CORNER) {
    path = getCornerHolePatternsPath();
  }

  _patterns = getDirectoryList(path);

  const int numPatterns = _patterns.size();
  if (numPatterns == 0) {
    return;
  }

  if (_pattern >= numPatterns) {
    _pattern = 0;
  }

  assert(_pattern >= 0 && _pattern < numPatterns);
  path = QDir(path).absoluteFilePath(_patterns.at(_pattern));

  _patternImg = QImage(path);
  ui->patternLabel->setPixmap(QPixmap::fromImage(
    _patternImg.scaled(130, 200, Qt::KeepAspectRatio, Qt::FastTransformation)));

  sideChanged(_side); // will update constraints and updateSliders();
  this->updateGeometry();

  if (!_originalImgSmall.isNull()) {
    updateResultImage();
  }
}

void
HoleDegradationDialog::setHole()
{
  //(the hole could not be made: its preview said so)
  if (!_resultHasHole) {
    return;
  }
  if (QMessageBox::question(this,
                            tr("Are you sure ?"),
                            tr("Do you want to apply this hole definitely ?"),
                            QMessageBox::Yes | QMessageBox::No) ==
      QMessageBox::Yes) {
    _degradedImg = _resultImg;
#if (QT_VERSION < QT_VERSION_CHECK(5, 5, 0))
    _degradedImg.setAlphaChannel(_resultImg.alphaChannel());
#else
    _degradedImg.setAlphaChannel(_resultImg.convertToFormat(QImage::Format_Alpha8));
#endif
    // _originalImgSmall = _originalImg.scaled(IMG_WIDTH, IMG_HEIGHT,
    // Qt::KeepAspectRatio, Qt::FastTransformation);

    ui->horizontalSlider->setMaximum(_originalImg.width());
    ui->verticalSlider->setMaximum(_originalImg.height());

    _holes.append(Hole(_horizontal, _vertical, _size, _color, _patternImg,
                       _type, _side, _pageBelow, _width, _intensity));
    // _originalLabel->setPixmap(QPixmap::fromImage(_originalImgSmall));
  }
}

void
HoleDegradationDialog::setOriginalImage(const QImage &img)
{
  _originalImg = img;
#if (QT_VERSION < QT_VERSION_CHECK(5, 5, 0))
  _originalImg.setAlphaChannel(img.alphaChannel());
#else
  _originalImg.setAlphaChannel(img.convertToFormat(QImage::Format_Alpha8));
#endif
  _originalImgSmall = img.scaled(
    IMG_WIDTH, IMG_HEIGHT, Qt::KeepAspectRatio, Qt::FastTransformation);

  ui->horizontalSlider->setMaximum(img.width());
  ui->verticalSlider->setMaximum(img.height());

  _degradedImg = _originalImg;
#if (QT_VERSION < QT_VERSION_CHECK(5, 5, 0))
  _degradedImg.setAlphaChannel(_originalImg.alphaChannel());
#else
  _degradedImg.setAlphaChannel(_originalImg.convertToFormat(QImage::Format_Alpha8));
#endif
  
  updateSliders();

  setupGUIImages();
}

void
HoleDegradationDialog::setupGUIImages()
{
  QLabel *pattern = ui->patternLabel;
  pattern->setFrameStyle(QFrame::Panel | QFrame::Sunken);
  pattern->setText(tr("pattern"));

  QImage _tmpPatternImg =
    QImage(QDir(getCenterHolePatternsPath())
             .absoluteFilePath(QStringLiteral("pattern1.png")));
  pattern->setPixmap(QPixmap::fromImage(_tmpPatternImg.scaled(
    130, 200, Qt::KeepAspectRatio, Qt::FastTransformation)));

  if (!_originalImgSmall.isNull()) {

    _originalLabel = ui->originalLabel;
    _originalLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    _originalLabel->setText(tr("original"));
    _originalLabel->setPixmap(QPixmap::fromImage(_originalImgSmall));

    _resultLabel = ui->resultLabel;
    _resultLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    _resultLabel->setText(tr("result"));
    _resultLabel->setPixmap(QPixmap::fromImage(_originalImgSmall));

    updateResultImage();

    this->updateGeometry();
  }
}

void
HoleDegradationDialog::updateResultImage()
{
  const QImage &img = _holes.isEmpty() ? _originalImg : _degradedImg;
  _resultHasHole = runGuarded(this, tr("Hole"), [&] {
        _resultImg = dc::HoleDegradation::addHole(img,
                                                  _patternImg,
                                                  QPoint(_horizontal, _vertical),
                                                  _size,
                                                  _type,
                                                  _side,
                                                  _color,
                                                  _pageBelow,
                                                  _width,
                                                  _intensity);
      });
  if (!_resultHasHole) {
    _resultImg = img;
  }

  _resultImgSmall = _resultImg.scaled(
    IMG_WIDTH, IMG_HEIGHT, Qt::KeepAspectRatio, Qt::FastTransformation);

  _resultLabel->setPixmap(QPixmap::fromImage(_resultImgSmall));
  updateZoom();
}

void
HoleDegradationDialog::updateZoom()
{
  int x = std::max(0, _horizontal);
  int y = std::max(0, _vertical);
  //int w = std::min(_patternImg.width()+_size, _resultImg.width());
  //int h = std::min(_patternImg.height()+_size, _resultImg.height());
  int w, h;
  if (_type == dc::HoleDegradation::HoleType::BORDER
      && (_side == dc::HoleDegradation::HoleSide::BORDER_LEFT ||
	  _side == dc::HoleDegradation::HoleSide::BORDER_RIGHT)) {
    w = std::min(_patternImg.height() + _size, _resultImg.width());
    h = std::min(_patternImg.width() + _size, _resultImg.height());
  }
  else {
    w = std::min(_patternImg.width() + _size, _resultImg.width());
    h = std::min(_patternImg.height() + _size, _resultImg.height());
  }

  QImage zoomImg = _resultImg.copy(QRect(x, y, w, h));

  ui->zoomLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
  ui->zoomLabel->setText(tr("zoom"));
  ui->zoomLabel->setPixmap(QPixmap::fromImage(zoomImg.scaled(
    ZOOM_WIDTH, ZOOM_HEIGHT, Qt::KeepAspectRatio, Qt::FastTransformation)));
}

void
HoleDegradationDialog::chooseColor()
{
  QColor color = QColorDialog::getColor(Qt::black,
                                        this,
                                        tr("Choose the color of background"),
                                        QColorDialog::ShowAlphaChannel);

  ui->colorLabel->setAutoFillBackground(true);
  QString values = QString::number(color.red()) + ", " +
                   QString::number(color.green()) + ", " +
                   QString::number(color.blue()) + ", " +
                   QString::number(color.alpha());

  ui->colorLabel->setStyleSheet("QLabel { background-color: rgba(" + values +
                                "); }");

  if (color.alpha() == 0)
    ui->colorLabel->setVisible(false);
  else
    ui->colorLabel->setVisible(true);

  colorChanged(color);
}

void
HoleDegradationDialog::choosePageBelow()
{
  //B: the dialog started in /DocCreator/Image, the root of the drive on
  // Windows, and a cancelled dialog still made the hole transparent
  QString path =
    QFileDialog::getOpenFileName(this,
                                 tr("Open File"),
                                 QString(),
                                 getReadImageFilter());
  if (path.isEmpty()) {
    return;
  }
  ui->belowLineEdit->setText(path); //no tr because no traduction for path

  setTransparent();
  belowChanged();
}

void
HoleDegradationDialog::chooseShadow()
{
  if (ui->shadowCheckBox->isChecked()) {
    widthChanged(DEFAULT_WIDTH);
    ui->widthSlider->setValue(_width);
    ui->widthSlider->setSliderPosition(_width);
    if (ui->verticalLabel->isVisible()) {
      ui->shadowLabel->setVisible(true);
      ui->widthLabel->setVisible(true);
      ui->widthSlider->setVisible(true);
      ui->intensityLabel->setVisible(true);
      ui->intensitySlider->setVisible(true);
    }
  }
  else {
    widthChanged(0); //reset the width if we don't use the shadow
    if (ui->verticalLabel->isVisible()) {
      ui->shadowLabel->setVisible(false);
      ui->widthLabel->setVisible(false);
      ui->widthSlider->setVisible(false);
      ui->intensityLabel->setVisible(false);
      ui->intensitySlider->setVisible(false);
    }
  }
}

void
HoleDegradationDialog::advancedOptionsClicked()
{
  if (ui->horizontalLabel->isVisible())
    hideAdvancedOptions();
  else
    showAdvancedOptions();
}

void
HoleDegradationDialog::hideAdvancedOptions()
{
  ui->horizontalLabel->setVisible(false);
  ui->horizontalSlider->setVisible(false);
  ui->verticalLabel->setVisible(false);
  ui->verticalSlider->setVisible(false);
  ui->sizeLabel->setVisible(false);
  ui->sizeSlider->setVisible(false);
  ui->shadowLabel->setVisible(false);
  ui->widthLabel->setVisible(false);
  ui->widthSlider->setVisible(false);
  ui->intensityLabel->setVisible(false);
  ui->intensitySlider->setVisible(false);

  this->adjustSize();
}

void
HoleDegradationDialog::showAdvancedOptions()
{
  ui->horizontalLabel->setVisible(true);
  ui->horizontalSlider->setVisible(true);
  ui->verticalLabel->setVisible(true);
  ui->verticalSlider->setVisible(true);
  ui->sizeLabel->setVisible(true);
  ui->sizeSlider->setVisible(true);

  if (ui->shadowCheckBox->isChecked()) {
    ui->shadowLabel->setVisible(true);
    ui->widthLabel->setVisible(true);
    ui->widthSlider->setVisible(true);
    ui->intensityLabel->setVisible(true);
    ui->intensitySlider->setVisible(true);
  }

  this->updateGeometry();
}

void
HoleDegradationDialog::borderButtonClicked()
{
  if (ui->topButton->isChecked())
    sideChanged(dc::HoleDegradation::HoleSide::BORDER_TOP);
  else if (ui->rightButton->isChecked())
    sideChanged(dc::HoleDegradation::HoleSide::BORDER_RIGHT);
  else if (ui->bottomButton->isChecked())
    sideChanged(dc::HoleDegradation::HoleSide::BORDER_BOTTOM);
  else if (ui->leftButton->isChecked())
    sideChanged(dc::HoleDegradation::HoleSide::BORDER_LEFT);
}

void
HoleDegradationDialog::cornerButtonClicked()
{
  if (ui->topLeftButton->isChecked())
    sideChanged(dc::HoleDegradation::HoleSide::CORNER_TOPLEFT);
  else if (ui->topRightButton->isChecked())
    sideChanged(dc::HoleDegradation::HoleSide::CORNER_TOPRIGHT);
  else if (ui->bottomRightButton->isChecked())
    sideChanged(dc::HoleDegradation::HoleSide::CORNER_BOTTOMRIGHT);
  else if (ui->bottomLeftButton->isChecked())
    sideChanged(dc::HoleDegradation::HoleSide::CORNER_BOTTOMLEFT);
}

void
HoleDegradationDialog::findBound(dc::HoleDegradation::HoleType type,
                                 int &minH,
                                 int &maxH,
                                 int &minV,
                                 int &maxV,
                                 dc::HoleDegradation::HoleSide side,
                                 const QImage &patternImg)
{
  switch (type) {
  case dc::HoleDegradation::HoleType::CENTER:
      minH = 0;
      maxH = _originalImg.width() - patternImg.width(); // + MARGIN;
      minV = 0;
      maxV = _originalImg.height() - patternImg.height(); // + MARGIN;
      break;

  case dc::HoleDegradation::HoleType::BORDER:
    switch (side) {
      case dc::HoleDegradation::HoleSide::BORDER_TOP:
          minH = -patternImg.width() + MARGIN;
          maxH = _originalImg.width() - MARGIN;
          minV = -patternImg.height() + MARGIN;
          maxV = 0;
          break;
      case dc::HoleDegradation::HoleSide::BORDER_RIGHT:
          minH = _originalImg.width() - patternImg.height();
          maxH = _originalImg.width() - MARGIN;
          minV = -patternImg.width() + MARGIN;
          //B: the width, as for the top and bottom borders: on a portrait
          // page, the lower part was out of reach
          maxV = _originalImg.height() - MARGIN;
          break;
      case dc::HoleDegradation::HoleSide::BORDER_BOTTOM:
          minH = -patternImg.width() + MARGIN;
          maxH = _originalImg.width() - MARGIN;
          minV = _originalImg.height() - patternImg.height();
          maxV = _originalImg.height() - MARGIN;
          break;
      case dc::HoleDegradation::HoleSide::BORDER_LEFT:
          minH = -patternImg.height() + MARGIN;
          maxH = 0;
          minV = -patternImg.width() + MARGIN;
          maxV = _originalImg.height() - MARGIN; //B: as for BORDER_RIGHT
          break;
      }
      break;

  case dc::HoleDegradation::HoleType::CORNER:
    switch (side) {
      case dc::HoleDegradation::HoleSide::CORNER_TOPLEFT:
          minH = -patternImg.width() + MARGIN;
          maxH = 0;
          minV = -patternImg.height() + MARGIN;
          maxV = 0;
          break;
      case dc::HoleDegradation::HoleSide::CORNER_TOPRIGHT:
          minH = _originalImg.width() - patternImg.width();
          maxH = _originalImg.width() - MARGIN;
          minV = -patternImg.height() + MARGIN;
          maxV = 0;
          break;
      case dc::HoleDegradation::HoleSide::CORNER_BOTTOMRIGHT:
          minH = _originalImg.width() - patternImg.width();
          maxH = _originalImg.width() - MARGIN;
          minV = _originalImg.height() - patternImg.height();
          maxV = _originalImg.height() - MARGIN;
          break;
      case dc::HoleDegradation::HoleSide::CORNER_BOTTOMLEFT:
          minH = -patternImg.width() + MARGIN;
          maxH = 0;
          minV = _originalImg.height() - patternImg.height();
          maxV = _originalImg.height() - MARGIN;
          break;
      }
      break;

  case dc::HoleDegradation::HoleType::NUM_HOLE_TYPES:
    default:
      minH = 0;
      maxH = 0;
      minV = 0;
      maxV = 0;
      break;
  }
}

/*
  B: the ranges were set with the signals of the sliders connected: a range
  that excluded the current value moved it, and its slot replaced the
  position sideChanged() had just computed, before it was given to the
  slider, and made the result image again, at each step. (The positions
  sideChanged() computes being on the bounds of the ranges, the clamped
  value was the same in the cases tried.) The signals are blocked, the
  position is the one the sliders could take, and the result image is made
  once, by the caller.
*/
void
HoleDegradationDialog::updateSliders()
{
  int minH, maxH, minV, maxV;
  findBound(_type, minH, maxH, minV, maxV, _side, _patternImg);

  const QSignalBlocker blockHorizontal(ui->horizontalSlider);
  const QSignalBlocker blockVertical(ui->verticalSlider);

  ui->horizontalSlider->setMinimum(minH);
  ui->horizontalSlider->setMaximum(maxH);
  ui->verticalSlider->setMinimum(minV);
  ui->verticalSlider->setMaximum(maxV);

  ui->verticalSlider->setValue(_vertical);
  ui->verticalSlider->setSliderPosition(_vertical);
  ui->horizontalSlider->setValue(_horizontal);
  ui->horizontalSlider->setSliderPosition(_horizontal);

  _vertical = ui->verticalSlider->value();
  _horizontal = ui->horizontalSlider->value();
}

void
HoleDegradationDialog::sideChanged(dc::HoleDegradation::HoleSide side)
{
  _side = side;

  if (_type == dc::HoleDegradation::HoleType::BORDER) {
    switch (side) {
    case dc::HoleDegradation::HoleSide::BORDER_TOP:
      _horizontal = 0;
      _vertical = 0;
      break;
    case dc::HoleDegradation::HoleSide::BORDER_RIGHT:
      _horizontal = _originalImg.width() - _patternImg.width();
      _vertical = 0;
      break;
    case dc::HoleDegradation::HoleSide::BORDER_BOTTOM:
      _horizontal = 0;
      _vertical = _originalImg.height() - _patternImg.height();
      break;
    case dc::HoleDegradation::HoleSide::BORDER_LEFT:
      _horizontal = 0;
      _vertical = 0;
      break;
    }
  }
  else if (_type == dc::HoleDegradation::HoleType::CORNER) {
    switch (side) {
    case dc::HoleDegradation::HoleSide::CORNER_TOPLEFT:
      _horizontal = 0;
      _vertical = 0;
      break;
    case dc::HoleDegradation::HoleSide::CORNER_TOPRIGHT:
      _horizontal = _originalImg.width() - _patternImg.width();
      _vertical = 0;
      break;
    case dc::HoleDegradation::HoleSide::CORNER_BOTTOMRIGHT:
      _horizontal = _originalImg.width() - _patternImg.width();
      _vertical = _originalImg.height() - _patternImg.height();
      break;
    case dc::HoleDegradation::HoleSide::CORNER_BOTTOMLEFT:
      _horizontal = 0;
      _vertical = _originalImg.height() - _patternImg.height();
      break;
    }
  }

  updateSliders();

  if (!_originalImgSmall.isNull()) {
    updateResultImage();
  }
}

void
HoleDegradationDialog::setTransparent()
{
  _color = QColor(255, 255, 255, 0);
  ui->colorLabel->setVisible(false);

  if (!_originalImgSmall.isNull()) {
    updateResultImage();
  }
}

void
HoleDegradationDialog::colorChanged(QColor color)
{
  _color = color;

  if (!_originalImgSmall.isNull()) {
    updateResultImage();
  }
}

void
HoleDegradationDialog::belowChanged()
{
  QString path;
  if (!ui->belowLineEdit->text().isEmpty()) {
    path = ui->belowLineEdit->text();
  }
  else {
    path = QString();
  }

  _pageBelow = QImage(path);

  if (!_originalImgSmall.isNull()) {
    updateResultImage();
  }
}

void
HoleDegradationDialog::horizontalChanged(int horizontal)
{
  _horizontal = horizontal;

  if (!_originalImgSmall.isNull()) {
    updateResultImage();
  }
}

void
HoleDegradationDialog::verticalChanged(int vertical)
{
  _vertical = vertical;

  if (!_originalImgSmall.isNull()) {
    updateResultImage();
  }
}

void
HoleDegradationDialog::sizeChanged(int size)
{
  _size = size;

  if (!_originalImgSmall.isNull()) {
    updateResultImage();
  }
}

void
HoleDegradationDialog::widthChanged(int width)
{
  _width = width;

  if (!_originalImgSmall.isNull()) {
    updateResultImage();
  }
}

void
HoleDegradationDialog::intensityChanged(int intensity)
{
  _intensity = shadowFactor(intensity);

  if (!_originalImgSmall.isNull()) {
    updateResultImage();
  }
}

void
HoleDegradationDialog::typeChanged(int type)
{
  _type = static_cast<dc::HoleDegradation::HoleType>(type);

  ui->borderGroupBox->setVisible(false);
  ui->cornerGroupBox->setVisible(false);

  if (_type == dc::HoleDegradation::HoleType::BORDER) {
    ui->borderGroupBox->setVisible(true);
    ui->topButton->setChecked(true);
    sideChanged(dc::HoleDegradation::HoleSide::BORDER_TOP);
  }
  else if (_type == dc::HoleDegradation::HoleType::CORNER) {
    ui->cornerGroupBox->setVisible(true);
    ui->topLeftButton->setChecked(true);
    sideChanged(dc::HoleDegradation::HoleSide::CORNER_TOPLEFT);
  }

  updatePatterns();

  if (!_originalImgSmall.isNull()) {
    updateResultImage();
  }
}

void
HoleDegradationDialog::changeEvent(QEvent *e)
{
  QDialog::changeEvent(e);
  switch (e->type()) {
    case QEvent::LanguageChange:
      ui->retranslateUi(this);
      break;
    default:
      break;
  }
}

void
HoleDegradationDialog::removeHole()
{
  if (!_holes.isEmpty()) {
    //(the list changes only if the remaining holes could be made again)
    QList<Hole> remaining = _holes;
    remaining.removeLast();

    //B: the original pixels were copied into the box of the last hole, in
    // _resultImg, which holds the hole being previewed too: that one was
    // made permanent; the other holes overlapping the box were erased, the
    // alpha channel lost (getCvMat() gives CV_8UC3), and row and column 0
    // skipped. The holes that remain are now made again, from the original.
    QImage degraded = _originalImg;
    const bool ok = runGuarded(this, tr("Hole"), [&] {
      for (const Hole &hole : remaining) {
        degraded = dc::HoleDegradation::addHole(degraded,
                                                hole.getPattern(),
                                                QPoint(hole.getX(), hole.getY()),
                                                hole.getSize(),
                                                hole.getType(),
                                                hole.getSide(),
                                                hole.getColor(),
                                                hole.getPageBelow(),
                                                hole.getShadowWidth(),
                                                hole.getShadowIntensity());
      }
    });
    if (!ok) {
      return;
    }
    _holes = remaining;
    _degradedImg = degraded;

    updateResultImage();
  }
}

//RANDOM

static int
countHole(dc::HoleDegradation::HoleType type)
{
  QString dirName;

  switch (type) {
  case dc::HoleDegradation::HoleType::CENTER:
      dirName = HoleDegradationDialog::getCenterHolePatternsPath();
      break;
  case dc::HoleDegradation::HoleType::BORDER:
      dirName = HoleDegradationDialog::getBorderHolePatternsPath();
      break;
  case dc::HoleDegradation::HoleType::CORNER:
      dirName = HoleDegradationDialog::getCornerHolePatternsPath();
      break;
  case dc::HoleDegradation::HoleType::NUM_HOLE_TYPES:
      break;
  }

  QStringList patterns = HoleDegradationDialog::getDirectoryList(dirName);

  return patterns.size();
}

/*
Allow to get the path of a pattern just with the type of hole and the number of the pattern
 */
static QString
getPath(dc::HoleDegradation::HoleType type, int pattern)
{
  QString path;

  if (type == dc::HoleDegradation::HoleType::CENTER) {
    path = HoleDegradationDialog::getCenterHolePatternsPath();
  }
  else if (type == dc::HoleDegradation::HoleType::BORDER) {
    path = HoleDegradationDialog::getBorderHolePatternsPath();
  }
  else if (type == dc::HoleDegradation::HoleType::CORNER) {
    path = HoleDegradationDialog::getCornerHolePatternsPath();
  }

  const QStringList patterns = HoleDegradationDialog::getDirectoryList(path);

  path = QDir(path).absoluteFilePath(patterns.at(pattern));

  return path;
}

bool
HoleDegradationDialog::containsHole(const QList<Hole> &holes,
             const QImage &pattern,
             int horizontal,
             int vertical,
             int size)
{
  const QPoint topLeft = QPoint(horizontal, vertical);
  const QPoint topRight = QPoint(horizontal + pattern.width() + size, vertical);
  const QPoint bottomLeft =
    QPoint(horizontal, vertical + pattern.height() + size);

  for (const Hole &hole : holes) {
    const int x = hole.getX();
    const int y = hole.getY();
    const int w = hole.getWidth();
    const int h = hole.getHeight();

    if (x < topRight.x() &&
	topLeft.x() < x + w &&
	y < bottomLeft.y() &&
        topLeft.y() < y + h) {
      return true;
    }
  }

  return false;
}

void
HoleDegradationDialog::generateHoles()
{
  // Random : How many hole :
  // int min = 1, max = 6;
  // int number = rand()%(max-min) + min;
  // for (int i = 0; i<number; i++)

  srand(time(nullptr)); // initialisation
  dc::HoleDegradation::HoleType type = dc::HoleDegradation::HoleType::CENTER;
  int hole = 0;
  int horizontal = 0, vertical = 0;
  int minH, maxH, minV, maxV;
  dc::HoleDegradation::HoleSide side = dc::HoleDegradation::HoleSide::BORDER_TOP;
  int size = 0;
  int minSize = -100;
  int maxSize =
    100; //bound between which we will choose the size : the variation of size that the pattern will undergo

  QImage pattern;
  bool contain = true;

  //B: rand() % (max - min) divided by zero when a range was empty (a
  // pattern of exactly the margin, a center pattern of the size of the
  // page), and the loop below had no end once no place was left for a
  // hole: the GUI hung. The ranges are now inclusive and may be empty,
  // and the number of tries is bounded.
  const auto randomIn = [](int minV, int maxV) {
    return (maxV <= minV) ? minV : minV + rand() % (maxV - minV + 1);
  };
  int nbTries = 0;

  do {
    if (++nbTries > NB_TRY_MAX * NB_TRY_MAX) {
      QMessageBox::information(this, tr("Random hole"),
                               tr("No place was found for a new hole."));
      return;
    }

    const int tmpType = rand() % 3; //random type

    if (tmpType == 0) { //Can't cast directly ? (error -fpermissive)
      type = dc::HoleDegradation::HoleType::CENTER;
    }
    else if (tmpType == 1) {
      type = dc::HoleDegradation::HoleType::BORDER;
    }
    else if (tmpType == 2) {
      type = dc::HoleDegradation::HoleType::CORNER;
    }

    const int numberOfHole = countHole(type);

    if (numberOfHole == 0) { //no pattern was loaded
      return;
    }

    hole = rand() % numberOfHole; //Select random hole among these that we count

    pattern = QImage(getPath(type, hole));
    if (pattern.isNull()) {
      continue;
    }

    if (type == dc::HoleDegradation::HoleType::BORDER
	|| type == dc::HoleDegradation::HoleType::CORNER) {
      int sideI = rand() % 4;
	if (type == dc::HoleDegradation::HoleType::BORDER) {
	  if (sideI == 0) {
	    side = dc::HoleDegradation::HoleSide::BORDER_TOP;
	  }
	  else if (sideI == 1) {
	    side = dc::HoleDegradation::HoleSide::BORDER_RIGHT;
	  }
	  else if (sideI == 2) {
	    side = dc::HoleDegradation::HoleSide::BORDER_BOTTOM;
	  }
	  else if (sideI == 3) {
	    side = dc::HoleDegradation::HoleSide::BORDER_LEFT;
	  }
	}
	else if (type == dc::HoleDegradation::HoleType::CORNER) {
	  if (sideI == 0) {
	    side = dc::HoleDegradation::HoleSide::CORNER_TOPLEFT;
	  }
	  else if (sideI == 1) {
	    side = dc::HoleDegradation::HoleSide::CORNER_TOPRIGHT;
	  }
	  else if (sideI == 2) {
	    side = dc::HoleDegradation::HoleSide::CORNER_BOTTOMRIGHT;
	  }
	  else if (sideI == 3) {
	    side = dc::HoleDegradation::HoleSide::CORNER_BOTTOMLEFT;
	  }
	}
    }

    findBound(type, minH, maxH,
	      minV, maxV, side, pattern); //set the right bound
    //B: a size change of -100 left a pattern smaller than 100 pixels (most
    // center and corner ones) with no width or height: such a hole was
    // invisible and overlapped no other one, so the page never got full.
    // At least half of the pattern is kept.
    const int minSizeP =
      std::max(minSize, -std::min(pattern.width(), pattern.height()) / 2);
    int nbRound = 0;
    do {
      horizontal = randomIn(minH, maxH);
      vertical = randomIn(minV, maxV);
      size = randomIn(minSizeP, maxSize);
      ++nbRound;
      contain = containsHole(_holes, pattern, horizontal, vertical, size);
    }
    while (contain && nbRound < NB_TRY_MAX);
    //While we don't find a place and that is not too much try

  }
  while (contain); //If we didn't have found a place, we generate a new hole

  //Update parameters
  _type = type;
  ui->typeComboBox->setCurrentIndex(static_cast<int>(type));

  _pattern = hole;
  updatePatterns();

  sideChanged(side);
  //Allow to set new side, update radio button, update result image in same time ans also set constraints

  //B: the position was set before the type, the pattern and the side:
  // the sliders clamped it to the ranges of the previous hole, and
  // sideChanged() then moved border and corner holes to the default
  // position of their side. The holes applied were not where
  // containsHole() had checked, and overlapped. The ranges are now those
  // of findBound() above.
  _size = size;
  ui->sizeSlider->setValue(size);
  _horizontal = horizontal;
  ui->horizontalSlider->setValue(horizontal);
  _vertical = vertical;
  ui->verticalSlider->setValue(vertical);
  updateResultImage();

  //update dialog (GUI)
  if (type == dc::HoleDegradation::HoleType::BORDER) {
    if (side == dc::HoleDegradation::HoleSide::BORDER_TOP) {
      ui->topButton->setChecked(true);
    }
    else if (side == dc::HoleDegradation::HoleSide::BORDER_RIGHT) {
      ui->rightButton->setChecked(true);
    }
    else if (side == dc::HoleDegradation::HoleSide::BORDER_BOTTOM) {
      ui->bottomButton->setChecked(true);
    }
    else if (side == dc::HoleDegradation::HoleSide::BORDER_LEFT) {
      ui->leftButton->setChecked(true);
    }
  }
  else if (type == dc::HoleDegradation::HoleType::CORNER) {
    if (side == dc::HoleDegradation::HoleSide::CORNER_TOPLEFT) {
      ui->topLeftButton->setChecked(true);
    }
    else if (side == dc::HoleDegradation::HoleSide::CORNER_TOPRIGHT) {
      ui->topRightButton->setChecked(true);
    }
    else if (side == dc::HoleDegradation::HoleSide::CORNER_BOTTOMRIGHT) {
      ui->bottomRightButton->setChecked(true);
    }
    else if (side == dc::HoleDegradation::HoleSide::CORNER_BOTTOMLEFT) {
      ui->bottomLeftButton->setChecked(true);
    }
  }
}
