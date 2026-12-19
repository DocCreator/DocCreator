#include "DrawCCs.hpp"

#include <cstdlib>
#include <iostream>
#include <opencv2/highgui/highgui.hpp>

int
main(int argc, char *argv[])
{
  if (argc != 3 && argc != 4) {
    std::cerr
      << "Usage: " << argv[0]
      << " inputImageFilename outputImageFilename [outImageFilename2]\n";
    exit(EXIT_FAILURE);
  }

  const char *inputImageFilename = argv[1];
  const char *outputImageFilename = argv[2];

#if CV_MAJOR_VERSION < 4
  const int grayFlag = CV_LOAD_IMAGE_GRAYSCALE;
#else
  const int grayFlag = cv::IMREAD_GRAYSCALE;
#endif
  cv::Mat img = cv::imread(inputImageFilename, grayFlag);
  if (img.empty()) {
    std::cerr << "ERROR: unable to read image file: " << inputImageFilename
              << "\n";
    exit(EXIT_FAILURE);
  }

  {
    cv::Mat outImg = drawCCs(img);

    const bool writeOk = cv::imwrite(outputImageFilename, outImg);
    if (!writeOk) {
      std::cerr << "ERROR: unable to write image file: " << outputImageFilename
		<< "\n";
      exit(EXIT_FAILURE);
    }
  }

  if (argc == 4) {
    const char *outputImageFilename2 = argv[3];

    cv::Mat outImg = drawCCsRandom(img);

    const bool writeOk = cv::imwrite(outputImageFilename2, outImg);
    if (!writeOk) {
      std::cerr << "ERROR: unable to write image file: " << outputImageFilename2
                << "\n";
      exit(EXIT_FAILURE);
    }
  }

#if 0
  cv::imshow("orig", img);
  cv::imshow("out", outImg);
  cv::waitKey(0);
#endif

  return 0;
}
