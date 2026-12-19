#ifndef DRAWCCS_HPP
#define DRAWCCS_HPP

#include <opencv2/core/core.hpp>

//The connected components of the binarisation of the grayscale image
// @a img, in colours on a black background (CV_8UC3, of the size of @a img).

//progressive colors
//It allows to see (somehow) the order of CCs.
extern cv::Mat drawCCs(const cv::Mat &img);

//random colors
extern cv::Mat drawCCsRandom(const cv::Mat &img);

#endif /* ! DRAWCCS_HPP */
