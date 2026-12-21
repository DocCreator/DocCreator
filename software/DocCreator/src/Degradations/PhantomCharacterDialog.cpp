#include "PhantomCharacterDialog.hpp"
#include "ui_PhantomCharacterDialog.h"
#include "PhantomCharacterQ.hpp"

#include <QLabel>
#include <cassert>

#include "Utils/Guarded.hpp"
#include "Utils/ImageUtils.hpp"

#include "appconstants.h"
#include "core/configurationmanager.h"


static const int IMG_WIDTH = 200;
static const int IMG_HEIGHT = 320;

static const int ZOOM_WIDTH = 200;
static const int ZOOM_HEIGHT = 200;
static const int ZOOM_X_INIT = 200;
static const int ZOOM_Y_INIT = 200;

//TODO: change GUI to be able to choose occurenceProbability directly and remove this function
static
float
getOccurenceProbability(int frequency)
{
  float occurenceProbability = 0.5f;
  if (frequency >= 2) {
    occurenceProbability = 0.7f;
  }
  else if (frequency == 1) {
    occurenceProbability = 0.4f;
  }
  else {
    assert(frequency <= 0);
    occurenceProbability = 0.15f;
  }
  return occurenceProbability;
}

PhantomCharacterDialog::PhantomCharacterDialog(QWidget *parent)
  : QDialog(parent)
  , ui(new Ui::PhantomCharacterDialog)
  , _originalLabel(nullptr)
  , _resultLabel(nullptr)
{
  ui->setupUi(this);
  _occurenceProbability = getOccurenceProbability( ui->frequencyComboBox->currentIndex() );
  _zoomX = ZOOM_X_INIT;
  _zoomY = ZOOM_Y_INIT;
  _phantomPatternsPath = getPhantomPatternPath();

  ui->xSlider->setValue(_zoomX);
  ui->ySlider->setValue(_zoomY);

  connect(ui->frequencyComboBox,
          SIGNAL(currentIndexChanged(int)),
          this,
          SLOT(frequencyChanged(int)));
  connect(
    ui->xSlider, SIGNAL(valueChanged(int)), this, SLOT(zoomXChanged(int)));
  connect(
    ui->ySlider, SIGNAL(valueChanged(int)), this, SLOT(zoomYChanged(int)));
}

PhantomCharacterDialog::~PhantomCharacterDialog()
{
  delete ui;
}

QString
PhantomCharacterDialog::getPhantomPatternPath()
{
  return Core::ConfigurationManager::get(AppConfigMainGroup,
                                         AppConfigPhantomPatternsFolderKey)
    .toString();
}

void
PhantomCharacterDialog::setOriginalImage(const QImage &img)
{
  _originalImg = img;
  _originalImgSmall = img.scaled(
    IMG_WIDTH, IMG_HEIGHT, Qt::KeepAspectRatio, Qt::FastTransformation);

  ui->xSlider->setMaximum(img.width() - ZOOM_WIDTH);
  ui->ySlider->setMaximum(img.height() - ZOOM_HEIGHT);

  setupGUIImages();
}

void
PhantomCharacterDialog::setupGUIImages()
{
  if (!_originalImgSmall.isNull()) {
    _originalLabel = ui->originalLabel;
    _originalLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    _originalLabel->setText(tr("original"));
    _originalLabel->setPixmap(QPixmap::fromImage(_originalImgSmall));

    _resultLabel = ui->resultLabel;
    _resultLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    _resultLabel->setText(tr("result"));

    ui->zoomLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    ui->zoomLabel->setText(tr("zoom"));

    updateResultImage();

    this->updateGeometry();
  }
}

void
PhantomCharacterDialog::updateResultImage()
{
  if (!runGuarded(this, tr("Phantom characters"), [this] {
        _resultImg = dc::PhantomCharacter::phantomCharacter(
          _originalImg, _occurenceProbability, _phantomPatternsPath);
      })) {
    _resultImg = _originalImg;
  }
  _resultImgSmall = _resultImg.scaled(
    IMG_WIDTH, IMG_HEIGHT, Qt::KeepAspectRatio, Qt::FastTransformation);
  _resultLabel->setPixmap(QPixmap::fromImage(_resultImgSmall));

  updateZoom();
}

void
PhantomCharacterDialog::updateZoom()
{
  int x = std::max(0, std::min(_zoomX, _resultImg.width() - ZOOM_WIDTH));
  int y = std::max(0, std::min(_zoomY, _resultImg.height() - ZOOM_HEIGHT));
  int w = std::min(ZOOM_WIDTH, _resultImg.width());
  int h = std::min(ZOOM_HEIGHT, _resultImg.height());

  _resultImgPart = _resultImg.copy(QRect(x, y, w, h));

  ui->zoomLabel->setPixmap(QPixmap::fromImage(_resultImgPart));
}

void
PhantomCharacterDialog::frequencyChanged(int frequency)
{
  _occurenceProbability = getOccurenceProbability( frequency );

  if (!_originalImgSmall.isNull()) {
    updateResultImage();
  }
}

void
PhantomCharacterDialog::zoomXChanged(int zoomX)
{
  _zoomX = zoomX;

  if (!_resultImg.isNull()) {
    updateZoom();
  }
}

void
PhantomCharacterDialog::zoomYChanged(int zoomY)
{
  _zoomY = zoomY;

  if (!_resultImg.isNull()) {
    updateZoom();
  }
}

void
PhantomCharacterDialog::changeEvent(QEvent *e)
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
