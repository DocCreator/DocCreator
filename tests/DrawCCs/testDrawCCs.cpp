/*
  drawCCs() and drawCCsRandom() of the DrawCCs program.

  B: an image without component (all white) read the first point of the
  first component, which did not exist. With a single component, or
  components that all started on the same row or column, the saturation or
  the value was 0/0, NaN, then converted to an int. The background was not
  initialised.
*/

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include <opencv2/core/core.hpp>

#include "DrawCCs.hpp"

namespace {

  //white, with a black square of @a size at (@a x, @a y) when @a size > 0
  cv::Mat
  makeImage(int x, int y, int size)
  {
    cv::Mat img(40, 50, CV_8UC1, cv::Scalar(255));
    if (size > 0) {
      img(cv::Rect(x, y, size, size)).setTo(cv::Scalar(0));
    }
    return img;
  }

  void
  checkDrawing(const cv::Mat &img, const cv::Mat &out)
  {
    REQUIRE(out.type() == CV_8UC3);
    REQUIRE(out.size() == img.size());
    for (int y = 0; y < img.rows; ++y) {
      for (int x = 0; x < img.cols; ++x) {
        const cv::Vec3b c = out.at<cv::Vec3b>(y, x);
        if (img.at<uchar>(y, x) == 255) {
          //the background is black
          REQUIRE(c == cv::Vec3b(0, 0, 0));
        }
        else {
          //a component is coloured: the value is at least 0.5
          REQUIRE(std::max({ c[0], c[1], c[2] }) >= 127);
        }
      }
    }
  }

} //namespace

TEST_CASE("drawCCs of an image without component")
{
  const cv::Mat img = makeImage(0, 0, 0);
  cv::Mat out;
  REQUIRE_NOTHROW(out = drawCCs(img));
  checkDrawing(img, out);
  REQUIRE_NOTHROW(out = drawCCsRandom(img));
  checkDrawing(img, out);
}

TEST_CASE("drawCCs of an image with a single component")
{
  const cv::Mat img = makeImage(10, 5, 8);
  checkDrawing(img, drawCCs(img));
  checkDrawing(img, drawCCsRandom(img));
}

TEST_CASE("drawCCs of components that start on the same row")
{
  cv::Mat img = makeImage(5, 5, 6);
  img(cv::Rect(30, 5, 6, 6)).setTo(cv::Scalar(0));
  checkDrawing(img, drawCCs(img));
  checkDrawing(img, drawCCsRandom(img));
}
