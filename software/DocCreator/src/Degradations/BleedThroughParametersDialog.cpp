#include "BleedThroughParametersDialog.hpp"
#include "ui_BleedThroughParametersDialog.h"

#include <QFileDialog>
#include <QMessageBox>
#include <QLabel>
#include <cassert>

#include "Degradations/BleedThroughQ.hpp"
#include "Utils/Guarded.hpp"
#include "Utils/ImageUtils.hpp"

BleedThroughParametersDialog::BleedThroughParametersDialog(QWidget *parent)
  : QDialog(parent)
  , ui(new Ui::BleedThroughParametersDialog)
  , _rectoLabel(nullptr)
  , _versoLabel(nullptr)
  , _bleedLabel(nullptr)
{
  ui->setupUi(this);

  ui->nbIterSpinBox->setValue(_params.getNbIterations());
  //B: the spin box takes no value below 1, and its valueChanged(1) came
  // before the connection below: it showed 1 while the parameters kept 0.
  // The preview then showed no bleed-through, and OK without touching the
  // spin box applied none and saved the recto unchanged. The parameters
  // take what the spin box shows.
  _params.setNbIterations(ui->nbIterSpinBox->value());

  connect(
    ui->versoImagePathButton, SIGNAL(clicked()), this, SLOT(versoChosen()));
  //connect(ui->versoImagePathLine, SIGNAL(textChanged(QString)), &params, SLOT(setPathToVersoImage(QString)));
  connect(ui->nbIterSpinBox,
          SIGNAL(valueChanged(int)),
          this,
          SLOT(nbIterationsChanged(int)));
}

static const int IMG_WIDTH = 240;
static const int IMG_HEIGHT = 360;

static const int BLEED_WIDTH = 220;
static const int BLEED_HEIGHT = 220;
static const int BLEED_X = 280;
static const int BLEED_Y = 320;

BleedThroughParametersDialog::~BleedThroughParametersDialog()
{
  delete ui;
}

static QImage
takePart(const QImage &img)
{
  int x = std::max(0, std::min(BLEED_X, img.width() - BLEED_WIDTH));
  int y = std::max(0, std::min(BLEED_Y, img.height() - BLEED_HEIGHT));
  int w = std::min(BLEED_WIDTH, img.width());
  int h = std::min(BLEED_HEIGHT, img.height());

  return img.copy(QRect(x, y, w, h));
}

/*
  @return the part of @a verso that faces the part of @a recto of
  takePart() in the result: the verso is mirrored, then scaled to the
  recto, as BleedThroughQ::apply() does.
  B: the part was taken from the verso as it was, then mirrored: from the
  other side of the page, and at the scale of the verso, not the recto's
  (and of another size when the verso was smaller): the preview did not
  show what the degradation gave.
*/
static QImage
versoPartFacing(const QImage &verso, const QImage &recto)
{
  return takePart(
    flippedImage(verso, true, false).scaled(recto.width(), recto.height()));
}

void
BleedThroughParametersDialog::setRectoImage(const QImage &rectoImg)
{
  _rectoImg = rectoImg;
  _rectoImgSmall = toGray(rectoImg.scaled(
    IMG_WIDTH, IMG_HEIGHT, Qt::KeepAspectRatio, Qt::FastTransformation));

  _rectoImgPart = takePart(rectoImg); //ROI should be interactively selectable
  if (!_versoImg.isNull()) {
    _versoImgPart = versoPartFacing(_versoImg, rectoImg);
  }

  setupGUIImages();
}

void
BleedThroughParametersDialog::setVersoImage(const QImage &versoImg)
{
  _versoImg = versoImg;
  _versoImgSmall = toGray(versoImg.scaled(
    IMG_WIDTH, IMG_HEIGHT, Qt::KeepAspectRatio, Qt::FastTransformation));
  _versoImgSmall = flippedImage(_versoImgSmall, true, false);

  if (!_rectoImg.isNull()) {
    _versoImgPart = versoPartFacing(versoImg, _rectoImg);
  }

  updateVersoImage();
}

void
BleedThroughParametersDialog::updateVersoImage()
{
  if (!_rectoImgSmall.isNull() && !_versoImgSmall.isNull()) {
    assert(_versoLabel);
    _versoLabel->setPixmap(QPixmap::fromImage(_versoImgSmall));

    updateBleedImage(_params.getNbIterations(), true);
  }
}

void
BleedThroughParametersDialog::setupGUIImages()
{
  if (!_rectoImgSmall.isNull()) {

    //QBoxLayout *layout = (QBoxLayout *)ui->verticalLayout; //this->layout();

    //QHBoxLayout *hl = new QHBoxLayout(this);

    QHBoxLayout *hl = ui->layoutLabels;

    _rectoLabel = new QLabel(this);
    _rectoLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    _rectoLabel->setText(tr("recto"));
    _rectoLabel->setPixmap(QPixmap::fromImage(_rectoImgSmall));

    _versoLabel = new QLabel(this);
    _versoLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    _versoLabel->setText(tr("verso"));
    QImage versoTmp(
      _rectoImgSmall.width(), _rectoImgSmall.height(), QImage::Format_RGB32);
    versoTmp.fill(0xffffffff);
    _versoLabel->setPixmap(QPixmap::fromImage(versoTmp));

    _bleedLabel = new QLabel(this);
    _bleedLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    _bleedLabel->setText(tr("result"));
    QImage bleedTmp(BLEED_WIDTH, BLEED_HEIGHT, QImage::Format_RGB32);
    bleedTmp.fill(0xffffffff);
    _bleedLabel->setPixmap(QPixmap::fromImage(bleedTmp));

    hl->addWidget(_rectoLabel);
    hl->addWidget(_versoLabel);
    hl->addWidget(_bleedLabel);

    this->updateGeometry();
  }
}

void
BleedThroughParametersDialog::versoChosen()
{
  //B: the dialog started in /DocCreator/Image, the root of the drive on
  // Windows. A cancelled dialog, or a file that was not an image, gave an
  // empty verso: its path was kept, and the preview was computed from an
  // empty image.
  const QString previous = ui->versoImagePathLine->text();
  QString path =
    QFileDialog::getOpenFileName(this,
                                 tr("Open File"),
                                 previous.isEmpty() ? QString() : QFileInfo(previous).absolutePath(),
                                 getReadImageFilter());
  if (path.isEmpty()) {
    return;
  }
  const QImage versoImg(path);
  if (versoImg.isNull()) {
    QMessageBox::warning(this, tr("Open File"), tr("Unable to read %1").arg(path));
    return;
  }

  ui->versoImagePathLine->setText(path);

  _params.setPathToVersoImage(path);
  //TODO: remove !
  _versoParams.setVersoDirPath(
    QFileInfo(path).absoluteDir().absolutePath()); //B

  if (!_rectoImgSmall.isNull()) {
    setVersoImage(versoImg);
  }
}

void
BleedThroughParametersDialog::updateBleedImage(int nbIter, bool fromZero)
{
  assert(!_rectoImgSmall.isNull() && !_versoImgSmall.isNull());
  assert(!_rectoImgPart.isNull() && !_versoImgPart.isNull());
  assert(_bleedLabel);
  assert(_rectoImgPart.size() == _versoImgPart.size());

  const int prevNbIter = _params.getNbIterations();
  int lNbIter = 0;
  QImage currRectoImg;
  if (!fromZero && prevNbIter < nbIter) {
    lNbIter = nbIter - prevNbIter;
    currRectoImg = _bleedImgPart;
  } else {
    lNbIter = nbIter;
    currRectoImg = _rectoImgPart.copy();
  }

  assert(currRectoImg.size() == _rectoImgPart.size());

  QImage bleedImgPart;
  if (!runGuarded(this, tr("Bleed-through"), [&] {
        bleedImgPart = dc::BleedThrough::bleedThroughInc(
          _rectoImgPart, currRectoImg, _versoImgPart, lNbIter);
      })) {
    return;
  }
  _bleedImgPart = bleedImgPart;

  _bleedLabel->setPixmap(QPixmap::fromImage(_bleedImgPart));
}

void
BleedThroughParametersDialog::nbIterationsChanged(int value)
{
  if (!_rectoImgSmall.isNull() && !_versoImgSmall.isNull()) {
    updateBleedImage(value, false);
  }

  _params.setNbIterations(value);
}

void
BleedThroughParametersDialog::changeEvent(QEvent *e)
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
