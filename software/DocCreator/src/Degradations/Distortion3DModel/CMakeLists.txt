cmake_minimum_required(VERSION 3.16)

# Set version variables to empty if not specified in project() call.
IF(POLICY CMP0048)
  CMAKE_POLICY(SET CMP0048 NEW)
ENDIF(POLICY CMP0048)

# Only interpret if() arguments as variables or keywords when unquoted. [Policy introduced in cmake 3.1]
IF(POLICY CMP0054)
  CMAKE_POLICY(SET CMP0054 NEW)
ENDIF(POLICY CMP0054)

# Honor visibility properties for all target types. [Policy introduced in cmake 3.3]
IF(POLICY CMP0063)
  CMAKE_POLICY(SET CMP0063 NEW)
ENDIF(POLICY CMP0063)


#B: CMAKE_MODULE_PATH and CMAKE_BUILD_TYPE were set here again, as in the
# root CMakeLists.txt, which this directory is a part of.

SET(TARGET Doc3D)
project(${TARGET})



#CMake 2.8.12 & up. 
# Cf http://www.kitware.com/blog/home/post/510
# enable @rpath in the install name for any shared library being built
# note: it is planned that a future version of CMake will enable this by default
SET(CMAKE_MACOSX_RPATH 1) 


#Surface_mesh library
SET(surface_mesh_SRCS
    thirdparty/surface_mesh/IO.cpp
    thirdparty/surface_mesh/IO_obj.cpp
    thirdparty/surface_mesh/IO_off.cpp
    thirdparty/surface_mesh/IO_poly.cpp
    thirdparty/surface_mesh/IO_stl.cpp
    thirdparty/surface_mesh/Surface_mesh.cpp
    )
SET(surface_mesh_HDRS
    thirdparty/surface_mesh/IO.h
    thirdparty/surface_mesh/properties.h
    thirdparty/surface_mesh/Surface_mesh.h
    thirdparty/surface_mesh/types.h
    thirdparty/surface_mesh/Vector.h
)
#file(GLOB_RECURSE surface_mesh_HDRS thirdparty/surface_mesh/*.h)
ADD_LIBRARY(surface_mesh STATIC ${surface_mesh_SRCS} ${surface_mesh_HDRS})
TARGET_INCLUDE_DIRECTORIES(surface_mesh PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty)
SET_TARGET_PROPERTIES(surface_mesh PROPERTIES POSITION_INDEPENDENT_CODE ON) #COMPILE_FLAGS "-fPIC")
#Build as static library to avoid visibility problems 



## Qt
#B: Qt was looked for again here, Qt 6 first and not REQUIRED, whatever
# DOCCREATOR_QT_VERSION said, and QT_LIBRARIES and QT_VERSION_MAJOR set
# anew: with Qt 5 chosen and Qt 6 installed, this library was built with
# Qt 6, and DocCreator, which links it, with Qt 5. QT_LIBRARIES and
# QT_VERSION_MAJOR are those of the root CMakeLists.txt, which found Qt.
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
IF(NOT QT_VERSION_MAJOR)
  MESSAGE(FATAL_ERROR "Doc3D is a part of DocCreator: configure the root directory, which finds Qt")
ENDIF()

#OpenGL
#B: is it really necessary ? should be found by Qt !?
FIND_PACKAGE(OpenGL REQUIRED) 
IF(NOT OPENGL_FOUND)
  MESSAGE(SEND_ERROR "Failed to find OpenGL.")
ENDIF(NOT OPENGL_FOUND)

SET(EIGEN_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/eigen-3.3.7)


# Generate GLWidget.hpp from GLWidget.hpp.in according to Qt version.
# (Hack: see GLWidget.hpp.in for details)
# B: decided from Qt6Widgets_FOUND, which a Qt 6 found here but not used
# by DocCreator set too: from the Qt of the root CMakeLists.txt now.
if (QT_VERSION_MAJOR EQUAL 5 AND Qt5Widgets_VERSION VERSION_LESS 5.4.0)
  set(QGL_CLASS QGLWidget)
else()
  set(QGL_CLASS QOpenGLWidget)
endif()
message(STATUS "Use ${QGL_CLASS} as OpenGL widget.")
configure_file(src/GLWidget.hpp.in src/GLWidget.hpp @ONLY)


SET(DOC3D_HEADERS
  ${CMAKE_CURRENT_BINARY_DIR}/src/GLWidget.hpp #./src/GLWidget.hpp
  ./src/MeshWindow.hpp
  ./src/TexCoordComputation.hpp
  ./src/TexCoordComputationB.hpp
  ./src/TexCoordComputationCommon.hpp
  ./src/RandomScreenshotsParamsDialog.hpp
  ./src/Mesh2SurfaceMesh.hpp
  ./src/shader_sphere.hpp
  )

SET(DOC3D_SOURCES
  ./src/GLWidget.cpp
  ./src/MeshWindow.cpp
  ./src/TexCoordComputation.cpp
  ./src/TexCoordComputationB.cpp
  ./src/TexCoordComputationCommon.cpp
  ./src/RandomScreenshotsParamsDialog.cpp
  ./src/Mesh2SurfaceMesh.cpp
  )


SET(SRCS ${DOC3D_HEADERS} ${DOC3D_SOURCES})



SET(DOC3D_INCLUDE_DIRS_LOCAL "${QT_QTCORE_INCLUDE_DIR};${QT_QTGUI_INCLUDE_DIR};${QT_QTOPENGL_INCLUDE_DIR};${OPENGL_INCLUDE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/thirdparty;${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/src;${CMAKE_CURRENT_BINARY_DIR}/src;${CMAKE_CURRENT_BINARY_DIR}/../..;${EIGEN_INCLUDE_DIR}")
#Added "${CMAKE_CURRENT_SOURCE_DIR}/src;${CMAKE_CURRENT_BINARY_DIR}/src" for generated GLWidget.hpp compilation
# and ";${CMAKE_CURRENT_BINARY_DIR}/../.." to be able to still do : #include "Degradations/Distortion3DModel/src/GLWidget.hpp"

SET(DOC3D_INCLUDE_DIRS "${DOC3D_INCLUDE_DIRS_LOCAL}" PARENT_SCOPE)

#${OPENGL_LIBRARIES} lists X11, Xext, ...
# In Tulip CMakeLists.txt :
#IF(WIN32)
#  SET(GL_LDFLAGS "-l${OPENGL_gl_LIBRARY} -l${OPENGL_glu_LIBRARY} ${GLEW_LIBRARY}")
#ELSE(WIN32)
#  SET(GL_LDFLAGS "${OPENGL_gl_LIBRARY} ${OPENGL_glu_LIBRARY} ${GLEW_LIBRARY}")
#ENDIF(WIN32)


#B: ADD_DEFINITIONS(-DSRC_DIR="${CMAKE_CURRENT_SOURCE_DIR}") was here. It
# put the absolute path of this directory on the command line of every
# source it compiles, and not one of them names SRC_DIR. The only code that
# does is the USE_SHADER_FILES branch of
# framework/src/Degradations/Distortion3DModel/src/GLRenderer.cpp, which
# belongs to another target, and would not have seen this define anyway.

SET(DOC3D_AUX_LIBRARIES "${QT_QTMAIN_LIBRARY};${QT_LIBRARIES};${OPENGL_LIBRARIES};surface_mesh;Distortion3DCommon;${DocCreator_LIBRARIES}")


# Cf http://www.kitware.com/blog/home/post/510
#As CMAKE_MACOSX_RPATH is defined to 1,
# Cmake  will automatically add an RPATH to this executable which is the absolute location of libDocCreator in the build tree.


ADD_LIBRARY(${PROJECT_NAME} STATIC ${SRCS})
TARGET_INCLUDE_DIRECTORIES(${PROJECT_NAME} PUBLIC ${DOC3D_INCLUDE_DIRS_LOCAL})
TARGET_LINK_LIBRARIES(${PROJECT_NAME} ${DOC3D_AUX_LIBRARIES})
TARGET_COMPILE_OPTIONS(${PROJECT_NAME} PRIVATE ${WARNING_FLAGS})
SET_TARGET_PROPERTIES(${PROJECT_NAME} PROPERTIES
  CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )



# the install RPATH for bar to find foo in the install tree.
# if the install RPATH is not provided, the install bar will have none
SET_TARGET_PROPERTIES(${PROJECT_NAME} PROPERTIES INSTALL_RPATH "@loader_path/../lib")


SET(DOC3D_LIBRARIES_LOCAL "${PROJECT_NAME};${DOC3D_AUX_LIBRARIES}")
SET(DOC3D_LIBRARIES "${DOC3D_LIBRARIES_LOCAL}" PARENT_SCOPE)

IF(BUILD_OTHER_PROGS_3D)

  ADD_EXECUTABLE(TestDoc3D WIN32 MACOSX_BUNDLE  ./test/testMeshWindow.cpp  ${SRCS})
  TARGET_INCLUDE_DIRECTORIES(TestDoc3D PRIVATE ${DOC3D_INCLUDE_DIRS_LOCAL} ${CMAKE_CURRENT_SOURCE_DIR}/src)
  TARGET_LINK_LIBRARIES(TestDoc3D ${DOC3D_LIBRARIES_LOCAL})
  TARGET_COMPILE_OPTIONS(TestDoc3D PRIVATE ${WARNING_FLAGS})
  SET_TARGET_PROPERTIES(TestDoc3D PROPERTIES COMPILE_FLAGS "${QTX_EXECUTABLE_COMPILE_FLAGS}")
  SET_TARGET_PROPERTIES(TestDoc3D PROPERTIES CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
    )

ENDIF(BUILD_OTHER_PROGS_3D)
