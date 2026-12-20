#include "StructureDetection.hpp"

#include <opencv2/highgui/highgui.hpp>
#include <opencv2/imgproc/imgproc.hpp>
#include <opencv2/core/version.hpp>
#if CV_VERSION_MAJOR >= 5
#include <opencv2/geometry.hpp> //minAreaRect, boundingRect, getAffineTransform, getRotationMatrix2D: moved out of imgproc in OpenCV 5
#endif
//#include <opencv2/photo/photo.hpp>

#include <leptonica/allheaders.h>
#include <tesseract/baseapi.h>

#include "Baseline.hpp"
#include "Binarization.hpp"

std::vector<cv::Rect>
StructureDetection::getBlocks(const cv::Mat &distanceMap, int char_height)
{
  // Then the images are binarized
  cv::Mat distance2 = cv::Mat(distanceMap.rows, distanceMap.cols, CV_8U);
  Binarization::binarize(distanceMap, distance2);

  cv::bitwise_not(distance2, distance2);

  // Then we close the image
  char_height /= 2;
  const cv::Mat element = cv::getStructuringElement(
    2,
    cv::Size(2 * char_height + 1, 2 * char_height + 1),
    cv::Point(char_height, char_height));

  cv::dilate(distance2, distance2, element);
  cv::erode(distance2, distance2, element);

  // We find the connected blocks and draw them on the background
  std::vector<cv::Rect> blocks;
  std::vector<std::vector<cv::Point>> contours;
  cv::findContours(
		   distance2.clone(), contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_TC89_KCOS);

  for (const auto &contour : contours) {
    const cv::Rect r = cv::boundingRect(contour);
    if (r.area() > (distanceMap.cols * distanceMap.rows) * 0.005) {
      blocks.push_back(r);
    }
  }

  return blocks;
}

std::vector<cv::Rect>
StructureDetection::getWordBlocks(const cv::Mat &img_bin)
{
  std::vector<cv::Rect> blocks;
  //B: the lines were taken to be cols bytes apart, and the pixels one
  // byte: a part of an image (whose lines are further apart), or an image
  // of another type, was read wrongly
  if (img_bin.empty() || img_bin.type() != CV_8UC1) {
    return blocks;
  }

  tesseract::TessBaseAPI tess;

  tess.InitForAnalysePage();

  tess.SetImage(img_bin.data, img_bin.cols, img_bin.rows, 1,
                static_cast<int>(img_bin.step));

  //B: the iterator was never deleted, and a null one (no layout) only
  // guarded by an assert
  tesseract::PageIterator *iter = tess.AnalyseLayout();
  if (iter == nullptr) {
    return blocks;
  }
  //B: Next() was called before the first word was read: it was skipped
  if (!iter->Empty(tesseract::RIL_WORD)) {
    do {
      int left, top, right, bottom;
      if (iter->BoundingBox(tesseract::RIL_WORD, &left, &top, &right, &bottom)) {
        blocks.emplace_back(left, top, right - left, bottom - top);
      }
    } while (iter->Next(tesseract::RIL_WORD));
  }
  delete iter;

  return blocks;
}

int
StructureDetection::getCharacterHeight(const cv::Mat &img)
{
  return (int)Baseline::getCharacterHeight(img).first;
}

cv::Mat
StructureDetection::getDistanceMap(const cv::Mat &img_bin)
{
  cv::Mat distance = cv::Mat(img_bin.rows, img_bin.cols, CV_32SC1);

  // We compute the number of successive white pixels in the four directions for
  // each pixel
  for (int row = 0; row < img_bin.rows; ++row) {

    int *dst = distance.ptr<int>(row);
    const uchar *r = img_bin.ptr<uchar>(row);

    for (int col = 0; col < img_bin.cols; ++col) {

      int sum_h = 0;
      int sum_v = 0;

      // Horizontal
      // left
      for (int i = col; i >= 0; --i) {
        if (r[i] == 0) //if (img_bin.at<uchar>(row, i) == 0)
          break;
        ++sum_h;
      }
      // right
      for (int i = col; i < img_bin.cols; ++i) {
        if (r[i] == 0) //if (img_bin.at<uchar>(row, i) == 0)
          break;
        ++sum_h;
      }

      // Vertical
      // left
      for (int i = row; i >= 0; --i) {
        if (img_bin.at<uchar>(i, col) == 0)
          break;
        ++sum_v;
      }
      // right
      for (int i = row; i < img_bin.rows; ++i) {
        if (img_bin.at<uchar>(i, col) == 0)
          break;
        ++sum_v;
      }

      //distance.at<int>(row, col) = sum_h*img_bin.rows + sum_v*img_bin.cols;
      dst[col] = sum_h * img_bin.rows + sum_v * img_bin.cols;
    }
  }

  cv::Mat distance2 = cv::Mat(img_bin.rows, img_bin.cols, CV_8U);

  // We normalize to get an understandable image
  cv::normalize(distance, distance2, 0, 255, cv::NORM_MINMAX, CV_8U);

  return distance2;
}
