#include "BleedThroughQ.hpp"
#include <QDebug>
#include <QProgressDialog>
#include "Utils/convertor.h"
#include "Utils/ImageUtils.hpp"


namespace dc {

  namespace BleedThrough {

    QImage bleedThrough(const QImage &imgRecto, const QImage &imgVerso, int nbIters, QPoint pos, int numThreads)
    {
      const cv::Mat originalRectoMat = Convertor::getCvMat(imgRecto);
      const cv::Mat imgRectoMat = originalRectoMat.clone();
      const cv::Mat imgVersoMat = Convertor::getCvMat(imgVerso);

      cv::Mat out = dc::BleedThrough::bleedThroughInc(originalRectoMat, imgRectoMat, imgVersoMat, nbIters, cv::Point(pos.x(), pos.y()), numThreads);

      return Convertor::getQImage(out);
    }
    
    QImage bleedThroughInc(const QImage &originalRecto, const QImage &imgRecto, const QImage &imgVerso, int nbIters, QPoint pos, int numThreads)
    {
      const cv::Mat originalRectoMat = Convertor::getCvMat(originalRecto);
      const cv::Mat imgRectoMat = Convertor::getCvMat(imgRecto);
      const cv::Mat imgVersoMat = Convertor::getCvMat(imgVerso);

      cv::Mat out = dc::BleedThrough::bleedThroughInc(originalRectoMat, imgRectoMat, imgVersoMat, nbIters, cv::Point(pos.x(), pos.y()), numThreads);

      return Convertor::getQImage(out);
    }

  } //namespace BleedThrough



  void
  BleedThroughQ::setVerso(const QString &path)
  {
    //qDebug() << "BleedThrough::setVerso " << path;
    _verso = QImage(path);
    ////_verso = _verso.convertToFormat(QImage::Format_RGB32);
    _verso = flippedImage(_verso, true, false);
    //qDebug() << path << " " << _verso.isNull() << "\n";
    ////apply();
  }

  QImage
  BleedThroughQ::apply()
  {
    if (_verso.isNull()) {
      qDebug() << "BleedThrough: verso is null";
      return QImage();
    }

    QImage originalRecto = getBackGround();

    return apply(originalRecto);
  }

  QImage
  BleedThroughQ::apply(const QString &rectoPath)
  {
    if (_verso.isNull()) {
      qDebug() << "BleedThrough: verso is null";
      return QImage();
    }

    QImage originalRecto = QImage(rectoPath);

    return apply(originalRecto);
  }

  QImage
  BleedThroughQ::apply(QImage originalRecto)
  {
    assert(! _verso.isNull());

    //B: a null recto gave an empty cv::Mat, which bleedThroughInc() refuses
    // with an exception.
    if (originalRecto.isNull()) {
      qDebug() << "BleedThrough: recto is null";
      return QImage();
    }

    //qDebug() << metaObject()->className() << ":::"<< "APPLYING";


    const int width = originalRecto.width();
    const int height = originalRecto.height();

    //B: the stored verso was replaced by its copy scaled to this recto:
    // the next recto, of another size, got the verso scaled from that copy,
    // and each call lost some of its resolution
    const QImage imgVerso = _verso.scaled(width, height);

    assert(originalRecto.width() == imgVerso.width());
    assert(originalRecto.height() == imgVerso.height());

    QImage imgRecto = originalRecto.copy();


    //B: without a parent, the window modality blocked no window: the
    // parent of this object, when it is a widget, is its parent
    QProgressDialog progress(QStringLiteral("Bleed Through Effect"),
			     QStringLiteral("Cancel"),
			     0,
			     _nbIter,
			     qobject_cast<QWidget *>(parent()));
    progress.setWindowModality(Qt::WindowModal);

    
    const cv::Mat originalRectoMat = Convertor::getCvMat(originalRecto);
    cv::Mat imgRectoMat = Convertor::getCvMat(imgRecto);
    const cv::Mat imgVersoMat = Convertor::getCvMat(imgVerso);
    cv::Mat outMat; // = originalRectoMat.clone();
    
    const int lNbIter = _nbIter;
    for (int p = 0; p < lNbIter; ++p) {

      progress.setValue(p);

      if (progress.wasCanceled()) {
	break;
      }

      outMat = dc::BleedThrough::bleedThroughInc(originalRectoMat, imgRectoMat, imgVersoMat, 1, cv::Point(0, 0), -1);

      cv::swap(imgRectoMat, outMat);
      
      //B: some CODE DUPLICATION with bleedThroughMT0()
      //B: As we want to indicate progression, we are slower...

    }
    progress.setValue(lNbIter);

    QImage out = Convertor::getQImage(imgRectoMat);

    emit imageReady(out);

    return out;
  }      

  void
  BleedThroughQ::setVersoAndApply(const QString &versoPath)
  {
    setVerso(versoPath);
    apply();
  }

} //namespace dc
