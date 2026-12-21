#include "HoleDegradationQ.hpp"

#include "Utils/convertor.h"
#include <opencv2/imgproc/imgproc.hpp>

namespace dc {

  namespace HoleDegradation {

    /*
      @return @a img as a BGR matrix (CV_8UC3), or as a BGRA one (CV_8UC4)
      with @a withAlpha.

      B: Convertor::getCvMat() gives three channels whatever the image: the
      alpha of the hole colour was dropped, and a "transparent" hole (the
      button of the dialog, alpha 0) was white, opaque; the alpha channel
      of the image was lost too. The image keeps four channels when it has
      an alpha channel, or when the colour is not opaque.
    */
    static cv::Mat
    toCvMat(const QImage &img, bool withAlpha)
    {
      if (!withAlpha) {
	return Convertor::getCvMat(img);
      }
      const QImage rgba = img.convertToFormat(QImage::Format_RGBA8888);
      const cv::Mat wrapped(rgba.height(), rgba.width(), CV_8UC4,
			    const_cast<uchar *>(rgba.constBits()),
			    rgba.bytesPerLine());
      cv::Mat bgra;
      cv::cvtColor(wrapped, bgra, cv::COLOR_RGBA2BGRA);
      return bgra;
    }

    QImage
    addHole(const QImage &imgOriginal,
	    const QImage &pattern,
	    QPoint pos,
	    int size,
	    HoleType type,
	    HoleSide side,
	    const QColor &color,
	    const QImage &pageBelow,
	    int width,
	    float intensity)
    {
      //B: a pattern that could not be loaded gave an empty matrix, on which
      // cv::cvtColor() below threw: opening the hole dialog without its
      // pattern files crashed the application. No hole is made.
      if (pattern.isNull()) {
	return imgOriginal;
      }

      const bool withAlpha = imgOriginal.hasAlphaChannel() || color.alpha() < 255;
      const cv::Mat matOriginal = toCvMat(imgOriginal, withAlpha);
      cv::Mat matBelow;
      if (!pageBelow.isNull()) {
	matBelow = toCvMat(pageBelow, withAlpha);
	assert(matOriginal.type() == matBelow.type());
      }

      cv::Mat matPattern = Convertor::getCvMat(pattern); //TODO:OPTIM: getCvMat() produces a CV_8UC3 that we convert again. We should produce a grayscale image directly.
      if (matPattern.type() != CV_8UC1) {
	if (matPattern.type() == CV_8UC3) {
	  cv::cvtColor(matPattern, matPattern, cv::COLOR_BGR2GRAY);
	}
	else {
#if CV_MAJOR_VERSION < 3
	  const int code = CV_StsUnsupportedFormat;
#else
	  const auto code = cv::Error::StsUnsupportedFormat; //enum cv::Error::Code, required by cv::error() in OpenCV 5
#endif
	  CV_Error(code, "HoleDegradation: unhandled format");
	}
      }

      const cv::Scalar color4(color.blue(),
			      color.green(),
			      color.red(),
			      color.alpha());

      cv::Mat matOut = addHole(matOriginal,
			       matPattern,
			       cv::Point(pos.x(), pos.y()),
			       size,
			       type,
			       side,
			       color4,
			       matBelow,
			       width,
			       intensity);

      return Convertor::getQImage(matOut);
    }
    
    QImage addHoleAtRandom(const QImage &imgOriginal, const QImage &pattern, float ratioOutside, int size, HoleType type, HoleSide side, const QColor &color, const QImage &pageBelow, int width, float intensity)
    {
      //B: as in addHole(): a pattern that could not be loaded gave an empty
      // matrix, on which cv::cvtColor() below threw. No hole is made.
      if (pattern.isNull()) {
	return imgOriginal;
      }

      const bool withAlpha = imgOriginal.hasAlphaChannel() || color.alpha() < 255;
      const cv::Mat matOriginal = toCvMat(imgOriginal, withAlpha);
      cv::Mat matBelow;
      if (!pageBelow.isNull()) {
	matBelow = toCvMat(pageBelow, withAlpha);
	assert(matOriginal.type() == matBelow.type());
      }

      cv::Mat matPattern = Convertor::getCvMat(pattern); //TODO:OPTIM: getCvMat() procudes a CV_8UC3 that we convert again. We should produce a grayscale image directly.
      if (matPattern.type() != CV_8UC1) {
	if (matPattern.type() == CV_8UC3) {
	  cv::cvtColor(matPattern, matPattern, cv::COLOR_BGR2GRAY);
	}
	else {
#if CV_MAJOR_VERSION < 3
	const int code = CV_StsUnsupportedFormat;
#else
	const auto code = cv::Error::StsUnsupportedFormat; //enum cv::Error::Code, required by cv::error() in OpenCV 5
#endif
	CV_Error(code, "HoleDegradation: unhandled format");
	}
      }

      const cv::Scalar color4(color.blue(),
			      color.green(),
			      color.red(),
			      color.alpha());

      cv::Mat matOut = addHoleAtRandom(matOriginal,
				       matPattern,
				       size,
				       type,
				       ratioOutside, 
				       side,
				       color4,
				       matBelow,
				       width,
				       intensity);

      return Convertor::getQImage(matOut);
    }
    
  } //namespace HoleDegradation

  QImage
  HoleDegradationQ::apply()
  {
    QImage finalImg = dc::HoleDegradation::addHole(_original,
						   _pattern,
						   _pos,
						   _size,
						   _type,
						   _side,
						   _color,
						   _pageBelow,
						   _width,
						   _intensity);
    
    emit imageReady(finalImg);
    
    return finalImg;
  }


  
} //namespace dc
