
//B: for M_PI_2 with MSVC (cf ShadowBinding.cpp, Mesh.cpp), before any
// header that includes <cmath>
#define _USE_MATH_DEFINES

#include "GLRenderer.hpp"

#include <cassert>
#include <iostream>

#include <opencv2/highgui/highgui.hpp>
#include <opencv2/imgproc/imgproc.hpp>

#include "Mesh.hpp"
#include "brs.hpp"
#include "obj.hpp"

#include "GLMesh.hpp"

#if USE_NATIVE_OSMESA && ! defined(_WIN32)

#include <cstdlib> //getenv
#include <string>
#include <dlfcn.h> //dladdr, dlopen
#include <unistd.h> //access

#include "OSMesaLibrary.h"

/*
  Defined here, and not in a file of its own: GLFW, which calls it, comes
  after this library on the link line, and a linker that reads the archives
  once only takes from them the objects already needed. This one is.
*/
extern "C" const char *
dcOSMesaLibrary(void)
{
  //the names GLFW looks for, cf. glfw-<version>/src/osmesa_context.c
#if defined(__APPLE__)
  static const char *const NAMES[] = { "libOSMesa.8.dylib" };
#else
  static const char *const NAMES[] = { "libOSMesa.so.8", "libOSMesa.so.6" };
#endif

  //computed once: GLFW keeps the pointer for the whole of its call
  static const std::string library = []() -> std::string {
    const char *env = std::getenv("DOCCREATOR_OSMESA_LIBRARY");
    if (env != nullptr && env[0] != '\0') {
      return env;
    }

    Dl_info info;
    if (dladdr(reinterpret_cast<void *>(&dcOSMesaLibrary), &info) != 0 &&
	info.dli_fname != nullptr) {
      std::string dir = info.dli_fname;
      const std::string::size_type slash = dir.find_last_of('/');
      dir = (slash == std::string::npos) ? std::string(".") : dir.substr(0, slash);
      for (const char *name : NAMES) {
	const std::string path = dir + "/" + name;
	if (access(path.c_str(), R_OK) == 0) {
	  return path;
	}
      }
    }

    //the first one the system finds, as GLFW would
    for (const char *name : NAMES) {
      void *handle = dlopen(name, RTLD_LAZY | RTLD_LOCAL);
      if (handle != nullptr) {
	dlclose(handle);
	return name;
      }
    }
    return NAMES[0];
  }();

  return library.c_str();
}

#endif //USE_NATIVE_OSMESA && ! _WIN32


unsigned int GLRenderer::GLRenderer::ms_initialized = false;


#define BUFFER_OFFSET(i) ((char*)NULL + (i))


static const float DEFAULT_CAMERA_PHY = 0; //0.5f;
static const float DEFAULT_CAMERA_THETA = 0; //0.2f;
static const float DEFAULT_CAMERA_DIST = 0.87; //1.5f;
static const float DEFAULT_CAMERA_FOV = M_PI_2;

static const float DEFAULT_LIGHT_X = 0.1;
static const float DEFAULT_LIGHT_Y = 0.1;
static const float DEFAULT_LIGHT_Z = 5.0;

static const float DEFAULT_AMBIENT = 0.01;
static const float DEFAULT_DIFFUSE = 0.81;
static const float DEFAULT_SPECULAR = 0.16;
static const float DEFAULT_SPECULAR_EXPONENT = 6.0;


static const float DEFAULT_RANDOM_MIN_PHY = -0.2f;
static const float DEFAULT_RANDOM_MAX_PHY = 0.2f;
static const float DEFAULT_RANDOM_MIN_THETA = -0.2f;
static const float DEFAULT_RANDOM_MAX_THETA = 0.2f;

static const float DEFAULT_RANDOM_MIN_LIGHT_X = -4.0;
static const float DEFAULT_RANDOM_MAX_LIGHT_X = 4.0;
static const float DEFAULT_RANDOM_MIN_LIGHT_Y = -4.0;
static const float DEFAULT_RANDOM_MAX_LIGHT_Y = 4.0;
static const float DEFAULT_RANDOM_MIN_LIGHT_Z = 3.5;
static const float DEFAULT_RANDOM_MAX_LIGHT_Z = 5;

static const float DEFAULT_RANDOM_MIN_AMBIENT = 0.0f;
static const float DEFAULT_RANDOM_MAX_AMBIENT = 0.25f;
static const float DEFAULT_RANDOM_MIN_DIFFUSE = 0.71f;
static const float DEFAULT_RANDOM_MAX_DIFFUSE = 0.91f;
static const float DEFAULT_RANDOM_MIN_SPECULAR = 0.1f;
static const float DEFAULT_RANDOM_MAX_SPECULAR = 0.2f;



static
void error_callback(int /*error*/, const char* description)
{
    fputs(description, stdout);
}

static
void framebufferSize_callback(GLFWwindow *w, int width, int height)
{
  GLRenderer *wd = (GLRenderer *)glfwGetWindowUserPointer(w);
  wd->resizeGL(width, height);
}

static
cv::Mat
makeOpenGLImage(const cv::Mat &m)
{
  cv::Mat img;
  if (m.channels() == 1) {
    cv::cvtColor(m, img, cv::COLOR_GRAY2BGRA);
  }
  else if (m.channels() == 3) {
    cv::cvtColor(m, img, cv::COLOR_BGR2BGRA);
  }
  else if (m.channels() == 4) {
    img = m.clone();
  }
  else {
    //TODO
    std::cerr<<"***************************** image format is not handled\n";
    assert(false);
  }
  cv::flip(img, img, 0);
  return img;
}


/*
  B: m_window, the light, the material and the texture matrices were only
  assigned in the body, after the returns that leave the renderer invalid:
  if glfwInit() failed, the destructor gave the indeterminate m_window to
  glfwDestroyWindow(). They are all initialized here.
*/
GLRenderer::GLRenderer(int width, int height) : 
  m_window(nullptr),
  m_camera(),
  m_camPhy(DEFAULT_CAMERA_PHY),
  m_camTheta(DEFAULT_CAMERA_THETA),
  m_camDist(DEFAULT_CAMERA_DIST),
  m_camLookAt(Eigen::Vector3f::Zero()),
  m_camFov(DEFAULT_CAMERA_FOV),
  m_lightPos(DEFAULT_LIGHT_X, DEFAULT_LIGHT_Y, DEFAULT_LIGHT_Z, 1),
  m_ambient(Eigen::Vector3f::Constant(DEFAULT_AMBIENT)),
  m_diffuse(Eigen::Vector3f::Constant(DEFAULT_DIFFUSE)),
  m_specular(Eigen::Vector3f::Constant(DEFAULT_SPECULAR)),
  m_specularExponent(DEFAULT_SPECULAR_EXPONENT),
  m_useTexture(false),
  m_texMat(Eigen::Matrix3f::Identity()),
  m_object(nullptr),
  m_meshGL(nullptr),
  m_program(),
  m_textureId(0),
  m_samplerId(0),
  m_minFilter(GL_NEAREST), m_magFilter(GL_NEAREST),
  m_tex_width(0), m_tex_height(0),
  m_mesh(),
  m_useBackground(false),
  m_useBackgroundTexture(false),
  m_backgroundMesh(),
  m_backgroundObject(nullptr),
  m_backgroundMeshGL(nullptr),
  m_backgroundProgram(),
  m_backgroundTextureId(0),
  m_backgroundSamplerId(0),
  m_backgroundMinFilter(GL_NEAREST),
  m_backgroundMagFilter(GL_NEAREST),
  m_backgroundTexMat(Eigen::Matrix3f::Identity()),
  m_channels(3)
{
  if (ms_initialized == 0) {
    glfwSetErrorCallback(error_callback);

    if (! glfwInit()) {
      std::cerr<<"ERROR: glfwInit() failed\n";
      return; //the renderer stays invalid
    }
  }
  ms_initialized += 1;
  m_glfwInitialized = true;

  int window_width = width;
  int window_height = height;
  const int MAX_SIZE = 8192;
  if (window_width > MAX_SIZE || window_height > MAX_SIZE) {
    if (window_height > window_width) {
      window_width = (window_width*MAX_SIZE)/window_height;
      window_height = MAX_SIZE;
    }
    else {
      window_height = (window_height*MAX_SIZE)/window_width;
      window_width = MAX_SIZE;
    }
  }
  

  /*
    http://antongerdelan.net/opengl/glcontext2.html

    On Mac "only a limited set of OpenGL implementations are available; 4.1 and 3.3 on Mavericks, and 3.2 on pre-Mavericks. These are also limited to a "forward-compatible, core profile" context - the most conservative set of features with no backwards-compatibility support for features that have been made obsolete. "

    "The "forward compatible" profile disables all of the functionality from previous versions of OpenGL that has been flagged for removal in the future. If you get the OpenGL 3.2 or 4.x Quick Reference Card, then this means that all of the functions in blue font are not available. This future-proofs our code, and there's no other option on Mac. The "compatibility" profile doesn't flag any functions as deprecated, so for this to work we also must enable the "core" profile, which does mark deprecation. "

  */

  //for OpenGL 3.3
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);

  //for forward-compatible core profile
  ////glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

  /*
    With GLFW 3.3.2 with OSMesa
    if core profile is not requested
    it seems that the most recent supported OpenGL version is 3.1.
    If a more recent version is requested (without core profile), context creation will fail.

    Then, GLSL supported versions are only:
    1.10, 1.20, 1.30, 1.40, 1.00 ES, and 3.00 ES

    With core profile, context creation is ok for OpenGL 3.3 and GLSL 3.30 is supported.
  */

  glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE); //To have an invisible window
  
  //for anti-aliasing
  glfwWindowHint(GLFW_SAMPLES, 4);

#if USE_NATIVE_OSMESA
  /*
    B: the null platform creates an OSMesa context whatever this hint says,
    so rendering worked without it, but GLFW only tags the context as an
    OSMesa one when it is asked for: glfwGetOSMesaColorBuffer() checks that
    tag and fails with GLFW_NO_WINDOW_CONTEXT otherwise. render() reads the
    rendered pixels through that call.
  */
  glfwWindowHint(GLFW_CONTEXT_CREATION_API, GLFW_OSMESA_CONTEXT_API);
#endif //USE_NATIVE_OSMESA

  m_window = glfwCreateWindow(window_width, window_height, "GLRenderer", NULL, NULL);
  if (!m_window) {
    std::cerr<<"ERROR: unable to create window ("<<window_width<<"x"
	     <<window_height<<")\n";
    return; //the renderer stays invalid
  }

  glfwSetWindowUserPointer(m_window, this); //for framebufferSize_callback
  
  glfwMakeContextCurrent(m_window);
  gladLoadGL(glfwGetProcAddress); //B:without this, unable to call GL functions (ex: glGetString(GL_VERSION) fails)

  glfwSetFramebufferSizeCallback(m_window, framebufferSize_callback); 

  assert (glGetError () == GL_NO_ERROR);

  
  //B: framebufferSize_callback not called once ?
  //B: here ? 
  int fbWidth, fbHeight;
  glfwGetFramebufferSize(m_window, &fbWidth, &fbHeight);
  resizeGL(fbWidth, fbHeight);
  

  assert (glGetError () == GL_NO_ERROR);

  

  initializeGL();

  assert (glGetError () == GL_NO_ERROR);



   
}

//deletes the texture @a textureId and the sampler @a samplerId, if any,
//in the current context, and sets them to 0
static void
releaseTexture(GLuint &textureId, GLuint &samplerId)
{
  if (textureId != 0) {
    glDeleteTextures(1, &textureId);
    textureId = 0;
  }
  if (samplerId != 0) {
    glDeleteSamplers(1, &samplerId);
    samplerId = 0;
  }
}

GLRenderer::~GLRenderer()
{
  //B: the buffers were deleted in whatever context was current, if any:
  // the one of this renderer is made current first
  if (m_window) {
    glfwMakeContextCurrent(m_window);
    releaseTexture(m_textureId, m_samplerId);
    releaseTexture(m_backgroundTextureId, m_backgroundSamplerId);
  }
  delete m_object;
  delete m_meshGL;
  //B: the background was never deleted
  delete m_backgroundObject;
  delete m_backgroundMeshGL;

  //B: the constructor may have given up half way, so only undo what was done.
  if (m_window) {
    //GLFW reports an error when it was not initialized, even for a null window
    glfwDestroyWindow(m_window);
  }

  if (m_glfwInitialized) {
    assert(ms_initialized > 0);
    ms_initialized-=1;
    if (ms_initialized == 0) {
      glfwTerminate();
    }
  }
}



void GLRenderer::printGLInfos()
{
  std::cout<<" GLFW version: \""<<glfwGetVersionString()<<"\"\n";
  std::cout<<" OpenGL version: \"" << glGetString(GL_VERSION)<< "\""<<std::endl;
  /*
  std::cout << "OpenGL context: " << context()->format().majorVersion()
            << "." << context()->format().minorVersion()
            << " " << ((context()->format().profile() == QGLFormat::CoreProfile)? "Core":
                       (context()->format().profile() == QGLFormat::CompatibilityProfile)? "Compatibility":
                       "No profile")
            << "\n";
  */

  int maxTexSize = 0;
  glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTexSize);
  std::cout<<" GL_MAX_TEXTURE_SIZE="<<maxTexSize<<"\n";

  int dims[2];
  glGetIntegerv(GL_MAX_VIEWPORT_DIMS, dims);
  std::cout<<" GL_MAX_VIEWPORT_DIMS="<<dims[0]<<"x"<<dims[1]<<"\n";
  
}

/*
  Uncomment to read the shaders from the files of shaders/ at each run,
  instead of the strings compiled in below, which are generated from them.

  B: as it stands this does not compile: the branches it opens name a
  SRC_DIR that no target defines for this file. Whoever wants it back
  should make it a CMake option that sets the directory on this target,
  rather than a define carrying an absolute path into every build.
*/
//#define USE_SHADER_FILES

/*
#ifndef USE_SHADER_FILES
#include "shader_simple.hpp"
#include "shader_background.hpp"
#endif
*/

void GLRenderer::initializeGL()
{
  //B: printed on the standard output for every renderer, that is for
  // every call of degrade3D(), as were the sizes and each frame below:
  // a program writing its results there got them in the middle
#ifndef NDEBUG
  printGLInfos();
#endif

  glClearColor(0., 0., 0., 1.);

  glEnable(GL_DEPTH_TEST);

  GL_CHECK_ERROR_ALWAYS();
  
#ifdef USE_SHADER_FILES
  const bool ok = m_program.loadFromFiles(SRC_DIR"/shaders/simple.vert",
					  SRC_DIR"/shaders/simple.frag");
#else
#include "shader_simple.hpp"
  const bool ok = m_program.loadFromStrings(vs_simple, fs_simple);
#endif
  if (! ok) {
    std::cerr<<"ERROR: unable to load shaders\n";
    return; //the renderer stays invalid
  }  

  GL_CHECK_ERROR_ALWAYS();


  //B:TODO:OPTIM: no need for all that if we don't load a background image ????

  //For background :
#ifdef USE_SHADER_FILES
  const bool okP = m_backgroundProgram.loadFromFiles(SRC_DIR"/shaders/background.vert",
					       SRC_DIR"/shaders/background.frag");
#else
#include "shader_background.hpp"
  const bool okP = m_backgroundProgram.loadFromStrings(vs_background, fs_background);
#endif
  if (! okP) {
    std::cerr<<"ERROR: unable to load (background) shaders\n";
    return; //the renderer stays invalid
  }  

  m_backgroundMesh = makePlane();

  m_backgroundMeshGL = new GLMesh;
  m_backgroundMeshGL->init(m_backgroundMesh);

  m_backgroundObject = new GLObject;
  m_backgroundObject->attachShader(&m_backgroundProgram);

  m_backgroundObject->attachMesh(m_backgroundMeshGL);


  GL_CHECK_ERROR_ALWAYS();

  m_valid = true;
}

bool
GLRenderer::loadMesh(const std::string &meshFilename)
{
  bool result = false;

  //std::cout<<"loadMesh "<<meshFilename<<"\n";

  const std::string filename = meshFilename;

  Mesh &m = m_mesh;

  bool checkAndOptimize = false;

  if (isBRSFile(filename)) {
    result = readBRS(filename, m);
    if (!result) {
      std::cerr << "ERROR: unable to read BRS file: " << filename << "\n";
    }
    checkAndOptimize = false;
    //we consider that BRS files are already optimized !
  }
  else if (isOBJFile(filename)) {
    result = readOBJ(filename, m);
    if (! result) {
      std::cerr<<"ERROR: unable to read OBJ file: "<<filename<<"\n";
    }
    checkAndOptimize = true;
  }
  else {
    std::cerr<<"ERROR: unhandled file format for: "<<filename<<"\n";
    result = false;
  }

  if (! m_mesh.isValid()) {
    std::cerr<<"Mesh is not valid !\n";
    result = false;
  }

  if (result == false)
    return false;

  if (checkAndOptimize) {

    if (! check_EdgesH(m_mesh)) {
      std::cerr<<"Unable to handle this (non 2-manifold) mesh \n";
      result = false;
    }
    
    if (result == false)
      return false;
    
    m_mesh.removeDegenerateTrianglesIndices();
    //B: a mesh whose triangles were all degenerate passed the checks
    // above, and was then rendered with no triangle nor vertex:
    // GLMesh::init() read vertices[0] of an empty vector.
    if (! m_mesh.isValid()) {
      std::cerr<<"Mesh has only degenerate triangles !\n";
      return false;
    }
    m_mesh.removeNonReferencedVertices();
    //m_mesh.removeDuplicatedVertices(); //TODO:OPTIM:QUADRATIC !!!  
    keepOnlyLargestCC(m_mesh);
    
    m.optimizeTriangleOrdering();
    
  }

  assert(check_EdgesH(m_mesh));

  //B: a mesh without texture coordinates was accepted: every vertex
  // sampled the texel (0, 0), and the output was a flat colour, without
  // any error
  if (! m.hasTexCoords()) {
    std::cerr<<"ERROR: the mesh has no texture coordinates: "<<filename<<"\n";
    return false;
  }

  if (! m.hasNormals()) {
    m.computeNormals();
  }
  else {
    m.normalizeNormals();
  }
  
  initGLForMesh();

  updateCameraLookAt();


  //std::cout<<"Mesh has texcoords? "<<m_mesh.hasTexCoords()<<"\n";

  //update();

  return result;
}

void
GLRenderer::initGLForMesh()
{
  assert(m_mesh.isValid());

  m_mesh.unitize();



  GL_CHECK_ERROR_ALWAYS();

  //B: the mesh of a previous loadMesh() was not deleted
  delete m_object;
  m_object = nullptr;
  delete m_meshGL;
  m_meshGL = nullptr;

  m_meshGL = new GLMesh;

  GL_CHECK_ERROR_ALWAYS();

  m_meshGL->init(m_mesh);

  GL_CHECK_ERROR_ALWAYS();

  m_object = new GLObject;
  m_object->attachShader(&m_program);
  m_object->attachMesh(m_meshGL);
  //m_object->setTransformation(Matrix4f::Identity());

  GL_CHECK_ERROR_ALWAYS();
  
}

bool
GLRenderer::loadTexture(const std::string &imageFilename)
{
  bool result = false;
  
  cv::Mat image = cv::imread(imageFilename);
  result = (! image.empty());

  if (! image.empty()) {
    setTexture(image);
  }

  return result;
}

void
GLRenderer::setTexture(const cv::Mat &image)
{
  if (image.empty()) {
    std::cerr<<"GLRenderer::setTexture() image.empty() !\n";
    return;
  }

  cv::Mat img = makeOpenGLImage(image);

  GL_CHECK_ERROR_ALWAYS();

  //B: a second texture left the first, and its sampler, allocated
  glfwMakeContextCurrent(m_window);
  releaseTexture(m_textureId, m_samplerId);

  glGenTextures(1, &m_textureId);
  glBindTexture(GL_TEXTURE_2D, m_textureId);

  m_program.activate();

  GL_CHECK_ERROR_ALWAYS();
  
  glGenSamplers(1, &m_samplerId);
  glSamplerParameteri(m_samplerId, GL_TEXTURE_MIN_FILTER, m_minFilter);
  glSamplerParameteri(m_samplerId, GL_TEXTURE_MAG_FILTER, m_magFilter);

  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.cols, img.rows, 0, GL_BGRA, GL_UNSIGNED_BYTE, img.data);

  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

  GL_CHECK_ERROR_ALWAYS();

  //glGenerateMipmap(GL_TEXTURE_2D); 

  GL_CHECK_ERROR_ALWAYS();

  m_tex_width = img.cols;
  m_tex_height = img.rows;

  m_channels = image.channels();
  setUseTexture(true);
  //update();
}



void
GLRenderer::resizeGL(int w, int h)
{  
  glViewport(0, 0, w, h);

  assert(h > 0);
  m_camera.setPerspective(m_camFov, w/(float)h, .01, 10., 2.);

  GL_CHECK_ERROR_ALWAYS();
}

void
GLRenderer::updateCameraLookAt()
{
  Eigen::Vector3f camPos = m_camLookAt + m_camDist * Eigen::Vector3f(
								     std::sin(m_camPhy)*std::cos(m_camTheta),
								     std::sin(m_camTheta),
								     std::cos(m_camPhy)*std::cos(m_camTheta));
  
  m_camera.lookAt(camPos, m_camLookAt, Eigen::Vector3f::UnitY());

  
  //std::cout<<"camera.viewMatrix:\n"<<m_camera.getViewMatrix()<<"\n";
}

/*
  B: this used rand(), whose sequence belongs to the whole program: two
  threads rendering at the same time drew from the same state, and nothing
  could reproduce a rendering. The engine is now one object per call, like
  the one the other degradations take a seed for.
*/
static float
P_bounded_rand(cv::RNG &rng, float min, float max)
{
  return static_cast<float>(rng.uniform(static_cast<double>(min),
					static_cast<double>(max)));
}


void GLRenderer::paintGL(bool random, cv::RNG &rng)
{

  glfwMakeContextCurrent(m_window);

  if (random) {
    
    m_lightPos(0) = P_bounded_rand(rng, DEFAULT_RANDOM_MIN_LIGHT_X, DEFAULT_RANDOM_MAX_LIGHT_X);
    m_lightPos(1) = P_bounded_rand(rng, DEFAULT_RANDOM_MIN_LIGHT_Y, DEFAULT_RANDOM_MAX_LIGHT_Y);
    m_lightPos(2) = P_bounded_rand(rng, DEFAULT_RANDOM_MIN_LIGHT_Z, DEFAULT_RANDOM_MAX_LIGHT_Z);
    m_ambient = Eigen::Vector3f::Constant(P_bounded_rand(rng, DEFAULT_RANDOM_MIN_AMBIENT, DEFAULT_RANDOM_MAX_AMBIENT));
    m_diffuse = Eigen::Vector3f::Constant(P_bounded_rand(rng, DEFAULT_RANDOM_MIN_DIFFUSE, DEFAULT_RANDOM_MAX_DIFFUSE));
    m_specular = Eigen::Vector3f::Constant(P_bounded_rand(rng, DEFAULT_RANDOM_MIN_SPECULAR, DEFAULT_RANDOM_MAX_SPECULAR));
    //m_specularExponent = DEFAULT_SPECULAR_EXPONENT;

    m_camPhy = P_bounded_rand(rng, DEFAULT_RANDOM_MIN_PHY, DEFAULT_RANDOM_MAX_PHY);
    m_camTheta = P_bounded_rand(rng, DEFAULT_RANDOM_MIN_THETA, DEFAULT_RANDOM_MAX_THETA);
    updateCameraLookAt();
  }

  
  GL_CHECK_ERROR_ALWAYS();

  GL_CHECK_ERROR();

  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  GL_CHECK_ERROR_ALWAYS();


  if (m_useBackground) {
    
    m_backgroundProgram.activate();
    
    if (m_backgroundTextureId && m_useBackgroundTexture) {
      GL_CHECK_ERROR_ALWAYS();

      glBindTexture(GL_TEXTURE_2D, m_backgroundTextureId);

      glBindSampler(0, m_backgroundSamplerId);
      glSamplerParameteri(m_backgroundSamplerId, GL_TEXTURE_MIN_FILTER, m_backgroundMinFilter);
      glSamplerParameteri(m_backgroundSamplerId, GL_TEXTURE_MAG_FILTER, m_backgroundMagFilter);


      glActiveTexture(GL_TEXTURE0 + 0);
      glBindTexture(GL_TEXTURE_2D, m_backgroundTextureId);

      const GLint sampler = m_backgroundProgram.getUniformLocation("colorMap");

      //std::cout<<"background sampler="<<sampler<<"\n";
      
      glUniform1i(sampler, 0);

      GL_CHECK_ERROR_ALWAYS();

    }
    //else {
    //glBindTexture(GL_TEXTURE_2D, 0);
    //}

    const int useTextureLoc = m_backgroundProgram.getUniformLocation("use_texture");
    if (useTextureLoc >= 0)
      glUniform1i(useTextureLoc, m_useBackgroundTexture);

    if (m_useTexture) {
      const int texMatLoc = m_backgroundProgram.getUniformLocation("tex_matrix");
      if (texMatLoc >= 0)
	glUniformMatrix3fv(texMatLoc, 1, GL_FALSE, m_backgroundTexMat.data());
    }


    assert(m_backgroundObject);
    m_backgroundObject->draw(m_camera);

  }




  if (m_object) {

    m_program.activate();

    if (m_textureId != 0) {
      
      //B:TODO:DESIGN: not sure m_program is active !!?! 
      // It will fail if we have several programs !
      
      //std::cout<<"paintGL m_textureId="<<m_textureId<<"\n";
      
      GL_CHECK_ERROR_ALWAYS();
      
      glBindTexture(GL_TEXTURE_2D, m_textureId);

      glBindSampler(0, m_samplerId);
      glSamplerParameteri(m_samplerId, GL_TEXTURE_MIN_FILTER, m_minFilter);
      glSamplerParameteri(m_samplerId, GL_TEXTURE_MAG_FILTER, m_magFilter);
      
      glActiveTexture(GL_TEXTURE0 + 0);
      glBindTexture(GL_TEXTURE_2D, m_textureId);
      
      const GLint sampler = m_program.getUniformLocation("colorMap");
      
      glUniform1i(sampler, 0);

      //std::cout<<"texture sampler="<<sampler<<"\n";
      
      GL_CHECK_ERROR_ALWAYS();
    }
    
    {
      const int lightPosViewLoc = m_program.getUniformLocation("light_position_view");
      if (lightPosViewLoc >= 0) {
	Eigen::Vector4f lightPosView = m_camera.getViewMatrix() * m_lightPos;
	//std::cout<<"lightPosView: "<<lightPosView(0)<<", "<<lightPosView(1)<<", "<<lightPosView(2)<<"\n";
	glUniform3f(lightPosViewLoc, lightPosView(0), lightPosView(1), lightPosView(2));
      }
      
      const int lightAmbientLoc = m_program.getUniformLocation("light_ambient");
      if (lightAmbientLoc >= 0) {
	//std::cout<<"m_ambient: "<<m_ambient(0)<<", "<<m_ambient(1)<<", "<<m_ambient(2)<<"\n";
	glUniform3fv(lightAmbientLoc, 1, m_ambient.data());
      }
      const int lightDiffuseLoc = m_program.getUniformLocation("light_diffuse");
      if (lightDiffuseLoc >= 0) {
	//std::cout<<"m_diffuse: "<<m_diffuse(0)<<", "<<m_diffuse(1)<<", "<<m_diffuse(2)<<"\n";
	glUniform3fv(lightDiffuseLoc, 1, m_diffuse.data());
      }
      const int lightSpecularLoc = m_program.getUniformLocation("light_specular");
      if (lightSpecularLoc >= 0) {
	//std::cout<<"m_specular: "<<m_specular(0)<<", "<<m_specular(1)<<", "<<m_specular(2)<<"\n";
	glUniform3fv(lightSpecularLoc, 1, m_specular.data());
      }
      
      const int specularExpLoc = m_program.getUniformLocation("specular_exponent");
      if (specularExpLoc >= 0) {
	//std::cout<<"m_specularExponent: "<<m_specularExponent<<"\n";
	glUniform1f(specularExpLoc, m_specularExponent);
      }
      
      const int useTextureLoc = m_program.getUniformLocation("use_texture");
      if (useTextureLoc >= 0)
	glUniform1i(useTextureLoc, m_useTexture);
      
      if (m_useTexture) {
	const int texMatLoc = m_program.getUniformLocation("tex_matrix");
	if (texMatLoc >= 0) 
	  glUniformMatrix3fv(texMatLoc, 1, GL_FALSE, m_texMat.data());
      }

    }
    
    
    m_object->draw(m_camera);
  }


}


cv::Mat
GLRenderer::render(bool random, cv::RNG &rng)
{
  paintGL(random, rng);

  assert (glGetError () == GL_NO_ERROR);
  glFlush();
  assert (glGetError () == GL_NO_ERROR);

  int width = 0;
  int height = 0;
  glfwGetFramebufferSize(m_window, &width, &height);

  /*
    B: the result of glfwGetOSMesaColorBuffer() was dropped, and @a buffer
    was left uninitialised when it failed: the cv::Mat below then wrapped
    whatever was on the stack and cv::flip() wrote a megabyte through it.
  */
#if USE_NATIVE_OSMESA
  void *buffer = nullptr;
  if (! glfwGetOSMesaColorBuffer(m_window, &width, &height, nullptr, &buffer)
      || buffer == nullptr) {
    std::cerr<<"ERROR: unable to read the rendered image back\n";
    return cv::Mat();
  }

  // Output image Y-flipped because OpenGL. The buffer belongs to the
  // context, so it is wrapped and not owned, and must not outlive it.
  cv::Mat out(height, width, CV_8UC4, buffer);
  cv::flip(out, out, 0);
#else
  //glReadPixels() needs a buffer of its own, which the output owns
  cv::Mat out(height, width, CV_8UC4);
  glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, out.data);
  cv::flip(out, out, 0);
#endif

  if (m_channels == 1) {
    cv::cvtColor(out, out, cv::COLOR_RGBA2GRAY);
  }
  else if (m_channels == 3) {
    cv::cvtColor(out, out, cv::COLOR_RGBA2BGR);
  }
  else if (m_channels == 4) {

    //Warning: here, out may still point to "buffer"
    // (that will be deleted when the context is destroyed)
    // Thus we need to allocate a new image.
    //B: the two conversions above change the number of channels, so
    // cvtColor() reallocates and the result owns its pixels; this one does
    // not, hence the explicit destination.

    cv::Mat out2(out.size(), CV_8UC4);
    cv::cvtColor(out, out2, cv::COLOR_RGBA2BGRA);

    return out2;
  }

  return out;
}


void GLRenderer::update()
{
  //std::cout<<"-- update()\n";

  //the generator is only used to draw the light and the camera, which this
  //does not do
  cv::RNG unused;
  paintGL(false, unused);
}



void
GLRenderer::updateMeshGL()
{
  //for now, we delete & rebuild
  //TODO:OPTIM: do not re-allocate VBO if same size...

  delete m_meshGL;
  m_meshGL = new GLMesh;
  GL_CHECK_ERROR_ALWAYS();
  m_meshGL->init(m_mesh);
  GL_CHECK_ERROR_ALWAYS();
  assert(m_object);
  m_object->attachMesh(m_meshGL);
}




void
GLRenderer::setLightPos(float x, float y, float z)
{
  m_lightPos(0) = x;
  m_lightPos(1) = y;
  m_lightPos(2) = z;
  m_lightPos(3) = 1;
  
  //update();
}

void
GLRenderer::setAmbientDiffuseSpecular(Eigen::Vector3f a, Eigen::Vector3f d, Eigen::Vector3f s)
{
  m_ambient = a;
  m_diffuse = d;
  m_specular = s;

  //update();
}

void
GLRenderer::setSpecularExponent(float se)
{
  m_specularExponent = se;

  //update();
}

void
GLRenderer::setUseTexture(bool onoff)
{
  m_useTexture = onoff;

  //update();
}

void
GLRenderer::setTextureMatrix(const Eigen::Matrix3f &texMat)
{
  m_texMat = texMat;

  if (m_useTexture)
    update();
}

void
GLRenderer::applyTextureMatrix()
{
  if (m_mesh.hasTexCoords()) {

    for (uint32_t i=0; i<m_mesh.numVertices(); ++i) {
      Eigen::Vector3f v(m_mesh.texCoords[2*i+0], m_mesh.texCoords[2*i+1], 1);
      v = m_texMat * v;
      m_mesh.texCoords[2*i+0] = v[0];
      m_mesh.texCoords[2*i+1] = v[1];
      //TODO: divide by v[2] ????
    }

    updateMeshGL();
  
  }
  m_texMat = Eigen::Matrix3f::Identity();

  //update();
}

void
GLRenderer::applyViewMatrix()
{
  const Eigen::Matrix4f &viewMat = m_camera.getViewMatrix();
  for (uint32_t i=0; i<m_mesh.numVertices(); ++i) {
    Eigen::Vector4f v(m_mesh.vertices[3*i+0], m_mesh.vertices[3*i+1], m_mesh.vertices[3*i+2], 1);
    v = viewMat * v;
    m_mesh.vertices[3*i+0] = v[0];
    m_mesh.vertices[3*i+1] = v[1];
    m_mesh.vertices[3*i+2] = v[2];
    //TODO: divide by v[3] ???
  }

  updateMeshGL();

  
  resetViewMatrix();
}

void
GLRenderer::resetViewMatrix()
{
  m_camPhy = DEFAULT_CAMERA_PHY;
  m_camTheta = DEFAULT_CAMERA_THETA;
  m_camDist = DEFAULT_CAMERA_DIST;
  m_camLookAt = Eigen::Vector3f::Zero();
  m_camFov = DEFAULT_CAMERA_FOV;
  updateCameraLookAt();

  //update();
}

void
GLRenderer::setUseBackgroundTexture(bool onoff)
{
  m_useBackgroundTexture = onoff;
  m_useBackground = onoff;  //For now, setUSeTexture control both backgroundtexture & background presence
  
  if (m_mesh.isValid() && m_useBackground) {

    float minB[3], maxB[3];
    m_mesh.getAABB(minB, maxB);

    float s = 3;
    float sx = s*(maxB[0]-minB[0]);
    float sy = s*(maxB[1]-minB[1]);

    Eigen::Matrix4f t = Eigen::Matrix4f::Identity();
    //scale on X & Y
    t(0, 0) = sx; 
    t(1, 1) = sy; 
    //translation on Z 
    t(2, 3) = minB[2]; 
    m_backgroundObject->setTransformation(t);
  }


  //update();
}

void
GLRenderer::setBackgroundTexture(const cv::Mat &image)
{
  if (image.empty()) {
    std::cerr<<"GLRenderer::setBackgroundTexture image.empty() !\n";
    return;
  }

  cv::Mat img = makeOpenGLImage(image);

  GL_CHECK_ERROR_ALWAYS();

  glfwMakeContextCurrent(m_window);
  releaseTexture(m_backgroundTextureId, m_backgroundSamplerId); //cf setTexture()

  glGenTextures(1, &m_backgroundTextureId);
  glBindTexture(GL_TEXTURE_2D, m_backgroundTextureId);

  m_backgroundProgram.activate();

  GL_CHECK_ERROR_ALWAYS();

  glGenSamplers(1, &m_backgroundSamplerId);
  glSamplerParameteri(m_backgroundSamplerId, GL_TEXTURE_MIN_FILTER, m_backgroundMinFilter);
  glSamplerParameteri(m_backgroundSamplerId, GL_TEXTURE_MAG_FILTER, m_backgroundMagFilter);

  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.cols, img.rows, 0, GL_BGRA, GL_UNSIGNED_BYTE, img.data);

  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

  GL_CHECK_ERROR_ALWAYS();

  glGenerateMipmap(GL_TEXTURE_2D);

  GL_CHECK_ERROR_ALWAYS();

  m_channels = std::max(m_channels, image.channels());
  setUseBackgroundTexture(true);
  //update();

}

void
GLRenderer::setBackgroundTextureMatrix(const Eigen::Matrix3f &texMat)
{
  m_backgroundTexMat = texMat;
  
  if (m_useBackgroundTexture)
    update();
}
