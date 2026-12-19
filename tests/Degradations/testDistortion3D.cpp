#include <fstream>
#include <iostream>
#include <stdexcept>

#include <catch2/catch_test_macros.hpp>

#include "Degradations/Distortion3D.hpp"

#include <opencv2/imgproc/imgproc.hpp>
#include <opencv2/highgui/highgui.hpp> //DEBUG

#include "paths.hpp" //MESHES_PATH
#include "Degradations/FileUtils.hpp"
#include "testCommon.hpp" //checkEqual

static
void
testSimple0(int imageType)
{
  //Apply distortion3D degradation on image of given type.
  //Check that the output type is the same than the input type.
  //Check that the input image is not modified.
  //Check that the output size is the same than the input size.
  
  const int ROWS = 498; //bigger than all stain images to be sure they will be inserted.
  const int COLS = 499;
    
  cv::Mat img(ROWS, COLS, imageType);

  //add gaussian noise
  cv::randn(img, cv::Scalar::all(128), cv::Scalar::all(30));

  REQUIRE( imageType == img.type() );  

  const std::string meshFilename = dc::makePath(MESHES_PATH, "PlaneRegular.brs");
  const bool random = false;

  cv::Mat img2 = img.clone();
  assert(img2.type() == imageType);
  
  const cv::Mat out = dc::Distortion3D::degrade3D(img2, meshFilename, random);

  REQUIRE_FALSE( out.empty() );
  REQUIRE( out.type() == imageType );
  REQUIRE( checkEqual(img, img2) );
  REQUIRE( out.size() == img.size() );
  //the rendered image is read back from the OpenGL context: a failed read
  //used to give a buffer that was never written to
  REQUIRE( cv::countNonZero(out.reshape(1)) > 0 );
}

void
testSimple1(int imageType, int imageBackgroundType, int outputType)
{
  //Apply distortion3D degradation on image of given type, with background image of given type.
  //Check that the output type is the same than the input type.
  //Check that the input image is not modified.
  //Check that the input background image is not modified.
  //Check that the output size is the same than the input size.
  
  const int ROWS = 498; //bigger than all stain images to be sure they will be inserted.
  const int COLS = 499;
    
  cv::Mat img(ROWS, COLS, imageType);
  //add gaussian noise
  cv::randn(img, cv::Scalar::all(128), cv::Scalar::all(30));

  cv::Mat imgBackground(ROWS+13, COLS+17, imageBackgroundType);
  //add gaussian noise
  cv::randn(imgBackground, cv::Scalar::all(128), cv::Scalar::all(30));


  REQUIRE( imageType == img.type() );  
  REQUIRE( imageBackgroundType == imgBackground.type() );  

  
  const std::string meshFilename = dc::makePath(MESHES_PATH, "PlaneRegular.brs");
  const bool random = false;

  cv::Mat img2 = img.clone();
  assert(img2.type() == imageType);
  cv::Mat imgBackground2 = imgBackground.clone();
  assert(imgBackground2.type() == imageBackgroundType);
  
  const cv::Mat out = dc::Distortion3D::degrade3DWithBackground(img2, meshFilename, imgBackground2, random);

  //B: a declaration of degrade3DWithBackground() was pasted here, inside
  // the function body. It declared a second overload taking its images by
  // non-const reference, which nothing defines and nothing called.

  REQUIRE_FALSE( out.empty() );
  REQUIRE( out.type() == outputType );
  REQUIRE( checkEqual(img, img2) );
  REQUIRE( checkEqual(imgBackground, imgBackground2) );
  REQUIRE( out.size() == img.size() );
  REQUIRE( cv::countNonZero(out.reshape(1)) > 0 );
}

static
int getType(int index)
{
  if (index == 0) {
    return CV_8UC1;
  }
  else if (index == 1) {
    return CV_8UC3;
  }
  else if (index == 2) {
    return CV_8UC4;
  }
  REQUIRE( false );

  return 0;
}



/*
  The checks above are on the shape of the result. The content needs the
  seed: it is what says the rendered image was really read back, since a
  failed read used to give a buffer nothing had written to, whose content
  changed from one run to the next.
*/
static
void
testReproducible(int imageType)
{
  const int ROWS = 200;
  const int COLS = 201;

  cv::Mat img(ROWS, COLS, imageType);
  cv::randn(img, cv::Scalar::all(128), cv::Scalar::all(30));

  const std::string meshFilename = dc::makePath(MESHES_PATH, "PlaneRegular.brs");
  const bool random = true;

  const cv::Mat a = dc::Distortion3D::degrade3D(img, meshFilename, random, 42);
  const cv::Mat b = dc::Distortion3D::degrade3D(img, meshFilename, random, 42);
  const cv::Mat c = dc::Distortion3D::degrade3D(img, meshFilename, random, 43);

  REQUIRE_FALSE( a.empty() );
  REQUIRE( checkEqual(a, b) );        //same seed => same image
  REQUIRE_FALSE( checkEqual(a, c) );  //another seed => another image
}


/*
  An OBJ whose triangles are all degenerate passed the checks of
  loadMesh(), and the clean-up then left a mesh with no triangle nor
  vertex, whose vertices[0] GLMesh::init() read.
*/
static
void
testDegenerateOBJ()
{
  const std::string filename = "tmp_testDistortion3D_degenerate.obj";
  {
    std::ofstream out(filename.c_str(), std::ios::binary);
    out << "v 0 0 0\n"
           "v 1 0 0\n"
           "v 0 1 0\n"
           "f 1 1 2\n";
  }

  cv::Mat img(100, 101, CV_8UC3);
  cv::randn(img, cv::Scalar::all(128), cv::Scalar::all(30));

  REQUIRE_THROWS_AS( dc::Distortion3D::degrade3D(img, filename, false), std::invalid_argument );
}

/*
  A mesh without texture coordinates was accepted: every vertex sampled
  the texel (0, 0), and the output was a flat colour, without any error.
*/
static
void
testOBJWithoutTexCoords()
{
  const char *vertices =
    "v 0 0 0\n"
    "v 1 0 0\n"
    "v 0 1 0\n"
    "v 1 1 0\n";
  cv::Mat img(100, 101, CV_8UC3);
  cv::randn(img, cv::Scalar::all(128), cv::Scalar::all(30));

  const std::string withFilename = "tmp_testDistortion3D_texcoords.obj";
  {
    std::ofstream out(withFilename.c_str(), std::ios::binary);
    out << vertices
        << "vt 0 0\nvt 1 0\nvt 0 1\nvt 1 1\n"
           "f 1/1 2/2 3/3\n"
           "f 2/2 4/4 3/3\n";
  }
  REQUIRE_NOTHROW( dc::Distortion3D::degrade3D(img, withFilename, false) );

  const std::string withoutFilename = "tmp_testDistortion3D_notexcoords.obj";
  {
    std::ofstream out(withoutFilename.c_str(), std::ios::binary);
    out << vertices
        << "f 1 2 3\n"
           "f 2 4 3\n";
  }
  REQUIRE_THROWS_AS( dc::Distortion3D::degrade3D(img, withoutFilename, false), std::invalid_argument );
}

/*
  A mesh that could not be loaded gave an empty image, or no image saved,
  with only a message on the standard error: python got None.
*/
static
void
testMissingMesh()
{
  const std::string meshFilename = dc::makePath(MESHES_PATH, "doesNotExist.obj");
  cv::Mat img(100, 101, CV_8UC3, cv::Scalar::all(128));

  REQUIRE_THROWS_AS( dc::Distortion3D::degrade3D(img, meshFilename, false), std::invalid_argument );
  REQUIRE_THROWS_AS( dc::Distortion3D::degrade3DWithBackground(img, meshFilename, img, false), std::invalid_argument );
  REQUIRE_THROWS_AS( dc::Distortion3D::degrade3DN(img, 1, meshFilename, "tmp_testDistortion3D_missing", false), std::invalid_argument );
  REQUIRE_THROWS_AS( dc::Distortion3D::degrade3DWithBackgroundN(img, 1, meshFilename, img, "tmp_testDistortion3D_missing", false), std::invalid_argument );
}

/*
  The window of the renderer is at most 8192 pixels wide: a wider image
  was rendered, and returned, at the size of the window.
*/
static
void
testWiderThanTheWindow()
{
  cv::Mat img(10, 8200, CV_8UC3);
  cv::randn(img, cv::Scalar::all(128), cv::Scalar::all(30));
  const std::string meshFilename = dc::makePath(MESHES_PATH, "PlaneRegular.brs");

  const cv::Mat out = dc::Distortion3D::degrade3D(img, meshFilename, false);
  REQUIRE( out.size() == img.size() );
  REQUIRE( out.type() == img.type() );

  const cv::Mat outB = dc::Distortion3D::degrade3DWithBackground(img, meshFilename, img, false);
  REQUIRE( outB.size() == img.size() );
}


TEST_CASE( "Testing Distortion3D" )
{ 

  SECTION("Testing Distortion3D refuses a mesh with only degenerate triangles")
  {
    testDegenerateOBJ();
  }

  SECTION("Testing Distortion3D refuses a mesh without texture coordinates")
  {
    testOBJWithoutTexCoords();
  }

  SECTION("Testing Distortion3D throws when the mesh cannot be loaded")
  {
    testMissingMesh();
  }

  SECTION("Testing Distortion3D gives an image of the input size, wider than its window")
  {
    testWiderThanTheWindow();
  }

  SECTION("Testing Distortion3D produces output image of same type and size")
  {
    testSimple0(CV_8UC1);
    testSimple0(CV_8UC3);
    testSimple0(CV_8UC4);
  }

  SECTION("Testing Distortion3D is reproducible from a seed")
  {
    testReproducible(CV_8UC1);
    testReproducible(CV_8UC3);
    testReproducible(CV_8UC4);
  }

  SECTION("Testing Distortion3D with background produces output image of same type and size")
  {
    for (int i=0; i<3; ++i) {
      const int imgType = getType(i);
      for (int j=0; j<3; ++j) {
	const int imgBackgroundType = getType(j);
	const int outputType = getType(std::max(i, j));
	testSimple1(imgType, imgBackgroundType, outputType);
      }
    }
  }

}
