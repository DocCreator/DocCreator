
INCLUDE(DownloadVerified)

#Download eigen library if not done already
SET(EIGEN_VERSION "5.0.0")
#SHA256 of the content of eigen-${EIGEN_VERSION}.tar.gz (cf CONTENT_SHA256()
#in DownloadVerified.cmake), the same as that of a checkout of the tag
#(commit 549bf8c75b6aae071cde2f28aa48f16ee3ae60b0): change it when the
#version changes. GitLab makes the archive on demand: its bytes can change.
SET(EIGEN_CONTENT_SHA256 "816413e784ba76a4f927af1f909444edcff184dd933710db68a3235dbc11a3e9")
FETCH_ARCHIVE_CONTENT_VERIFIED("https://gitlab.com/libeigen/eigen/-/archive/${EIGEN_VERSION}/eigen-${EIGEN_VERSION}.tar.gz"
                               ${EIGEN_CONTENT_SHA256}
                               "eigen ${EIGEN_VERSION}"
                               "eigen-${EIGEN_VERSION}"
                               EIGEN_SRC_DIR)

SET(EIGEN_INCLUDE_DIR ${EIGEN_SRC_DIR})


#IndexBufferCompression library
SET(IndexBufferCompression_HDRS
  thirdparty/IndexBufferCompression/indexbuffercompressionformat.h
  thirdparty/IndexBufferCompression/indexbuffercompression.h
  thirdparty/IndexBufferCompression/indexbufferdecodetables.h
  thirdparty/IndexBufferCompression/indexbufferdecompression.h
  thirdparty/IndexBufferCompression/indexcompressionconstants.h
  thirdparty/IndexBufferCompression/readbitstream.h
  thirdparty/IndexBufferCompression/writebitstream.h
  )
SET(IndexBufferCompression_SRCS
  thirdparty/IndexBufferCompression/indexbuffercompression.cpp
  thirdparty/IndexBufferCompression/indexbufferdecompression.cpp
  )
ADD_LIBRARY(IndexBufferCompression STATIC ${IndexBufferCompression_SRCS} ${IndexBufferCompression_HDRS})
SET_TARGET_PROPERTIES(IndexBufferCompression
  PROPERTIES CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )
SET_TARGET_PROPERTIES(IndexBufferCompression PROPERTIES POSITION_INDEPENDENT_CODE ON) #COMPILE_FLAGS "-fPIC")
#Build as static library to avoid visibility problems 


#VertexCacheOptimizer library
ADD_LIBRARY(VertexCacheOptimizer STATIC thirdparty/VertexCacheOptimizer/VertexCacheOptimizer.hpp thirdparty/VertexCacheOptimizer/VertexCacheOptimizer.cpp)
SET_TARGET_PROPERTIES(VertexCacheOptimizer
  PROPERTIES CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )
SET_TARGET_PROPERTIES(VertexCacheOptimizer PROPERTIES POSITION_INDEPENDENT_CODE ON) #COMPILE_FLAGS "-fPIC")
#Build as static library to avoid visibility problems 



#lzham library
#Build as static library to avoid visibility problems 
SET(BUILD_SHARED_LIBS_SAVE ${BUILD_SHARED_LIBS})
SET(CMAKE_CXX_FLAGS_SAVE "${CMAKE_CXX_FLAGS}")
SET(BUILD_SHARED_LIBS OFF CACHE BOOL "build shared libs?" FORCE)
SET(CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} -fPIC")
#EXCLUDE_FROM_ALL: lzham is built for the targets that need it, and its
#install rules -- its libraries, and its headers, among which a zlib.h, into
#include/ -- are not run by "make install".
ADD_SUBDIRECTORY(${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/lzham_codec EXCLUDE_FROM_ALL)
SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS_SAVE}")
#If BUILD_SHARED_LIBS was not set before, remove it again: an empty cached
#value counts as "defined and false" and makes e.g. OpenCVConfig.cmake look
#for static OpenCV libraries on the next configure.
IF("${BUILD_SHARED_LIBS_SAVE}" STREQUAL "")
  UNSET(BUILD_SHARED_LIBS CACHE)
ELSE()
  SET(BUILD_SHARED_LIBS ${BUILD_SHARED_LIBS_SAVE} CACHE BOOL "build shared libs?" FORCE)
ENDIF()
FIND_PATH(LZHAM_INCLUDE_DIR lzham.h ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/lzham_codec/include NO_CMAKE_PATH NO_CMAKE_SYSTEM_PATH)
SET(LZHAM_LIBRARY lzhamdll)
LINK_DIRECTORIES(${CMAKE_BINARY_DIR}/thirdparty/lzham_codec/lzhamdll)



IF(BUILD_WITH_OSMESA)

#REM: must be available before Distortion3DCommon
#because OpenGL.hpp will include glad/glad.h

  FIND_PACKAGE(OSMesa REQUIRED)

  #Download GLFW library if not done already
  SET(GLFW_VERSION "3.3.8")
  #SHA256 of ${GLFW_VERSION}.tar.gz: change it when the version changes
  SET(GLFW_SHA256 "f30f42e05f11e5fc62483e513b0488d5bceeab7d9c5da0ffe2252ad81816c713")
  FETCH_ARCHIVE_VERIFIED("https://github.com/glfw/glfw/archive/refs/tags/${GLFW_VERSION}.tar.gz"
                         ${GLFW_SHA256}
                         "GLFW ${GLFW_VERSION}"
                         "glfw-${GLFW_VERSION}"
                         GLFW_SRC_DIR)

  ADD_DEFINITIONS(-DUSE_NATIVE_OSMESA=1)

  SET(GLFW_BUILD_DOCS OFF CACHE BOOL "Build the GLFW documentation")
  SET(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "Build the GLFW example programs")
  SET(GLFW_BUILD_TESTS OFF CACHE BOOL "Build the GLFW test programs")
  SET(GLFW_USE_OSMESA ON CACHE BOOL "Use OSMesa for offscreeen context creation")

  SET(GLFW_DIR ${GLFW_SRC_DIR})

  #EXCLUDE_FROM_ALL: built for the renderer, not installed (cf. lzham above)
  ADD_SUBDIRECTORY(${GLFW_DIR} ${CMAKE_CURRENT_BINARY_DIR}/glfw EXCLUDE_FROM_ALL)

  #B: GLFW opened OSMesa by its name only, which the system never searches
  # for next to the program: the copy the python wheels bundle next to their
  # module was not used. GLFW opens the library dcOSMesaLibrary() gives, cf.
  # src/OSMesaLibrary.h; GLFW is C, so the header declaring it is included
  # in its sources by the compiler. (No OSMesa build on Windows.)
  IF(NOT WIN32)
    TARGET_COMPILE_DEFINITIONS(glfw PRIVATE "_GLFW_OSMESA_LIBRARY=dcOSMesaLibrary()")
    TARGET_COMPILE_OPTIONS(glfw PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/src/OSMesaLibrary.h)
  ENDIF()

  SET(GLAD_GL_SRCS "${GLFW_DIR}/deps/glad/gl.h"
            "${GLFW_DIR}/deps/glad_gl.c")

  ADD_LIBRARY(GLAD_GL STATIC ${GLFW_DIR}/deps/glad/gl.h ${GLFW_DIR}/deps/glad_gl.c)
  TARGET_INCLUDE_DIRECTORIES(GLAD_GL PUBLIC ${GLFW_DIR}/deps)
  SET_TARGET_PROPERTIES(GLAD_GL PROPERTIES POSITION_INDEPENDENT_CODE ON) #COMPILE_FLAGS "-fPIC")
  
ELSE()

  #glad library
  IF(${CMAKE_SYSTEM_NAME} MATCHES "Windows")
    SET(glad_SRCS thirdparty/glad/src/glad.c)
    ADD_LIBRARY(GLAD_GL STATIC ${glad_SRCS} ${glad_HDRS})
    TARGET_INCLUDE_DIRECTORIES(GLAD_GL PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/glad/include)
    SET_TARGET_PROPERTIES(GLAD_GL PROPERTIES POSITION_INDEPENDENT_CODE ON) #COMPILE_FLAGS "-fPIC")
    #Build as static library to avoid visibility problems 
    SET(GLAD_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/glad/include)
    SET(GLAD_LIBRARIES "glad")
    #SET(GLAD_LIBRARIES "${GLAD_LIBRARIES};dl") #On Linux, to use glad, we need to link to dl
  ENDIF()

ENDIF()


SET(DISTORTION3D_MESH_HEADERS
  ./src/Mesh.hpp
  ./src/brs.hpp
  ./src/obj.hpp
)
SET(DISTORTION3D_MESH_SOURCES
  ./src/Mesh.cpp
  ./src/brs.cpp
  ./src/obj.cpp
)

ADD_LIBRARY(Distortion3DMesh STATIC ${DISTORTION3D_MESH_HEADERS} ${DISTORTION3D_MESH_SOURCES})
TARGET_INCLUDE_DIRECTORIES(Distortion3DMesh PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src PRIVATE "${LZHAM_INCLUDE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/thirdparty")
TARGET_LINK_LIBRARIES(Distortion3DMesh IndexBufferCompression VertexCacheOptimizer ${LZHAM_LIBRARY})
TARGET_COMPILE_OPTIONS(Distortion3DMesh PRIVATE ${WARNING_FLAGS})
SET_TARGET_PROPERTIES(Distortion3DMesh PROPERTIES POSITION_INDEPENDENT_CODE ON) #COMPILE_FLAGS "-fPIC")
SET_TARGET_PROPERTIES(Distortion3DMesh PROPERTIES CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )


SET(DISTORTION3D_COMMON_HEADERS
  ./src/GLRenderer.hpp
  ./src/GLMesh.hpp
  ./src/GLCamera.hpp
  ./src/GLObject.hpp
  ./src/OpenGL.hpp
  ./src/Shader.hpp
  ./src/shader_simple.hpp
  ./src/shader_background.hpp
)

SET(DISTORTION3D_COMMON_SOURCES
  ./src/GLCamera.cpp
  ./src/GLObject.cpp
  ./src/GLMesh.cpp
  ./src/Shader.cpp
)



SET(DISTORTION3D_COMMON_INCLUDE_DIRS "${EIGEN_INCLUDE_DIR};${LZHAM_INCLUDE_DIR};${OpenCV_INCLUDE_DIRS};${CMAKE_CURRENT_SOURCE_DIR}/src;${CMAKE_CURRENT_SOURCE_DIR}/thirdparty")
IF(BUILD_WITH_OSMESA)
  SET(DISTORTION3D_COMMON_INCLUDE_DIRS "${DISTORTION3D_COMMON_INCLUDE_DIRS};${GLFW_DIR}/include;${GLFW_DIR}/deps;${OSMESA_INCLUDE_DIR}")
ENDIF()

ADD_LIBRARY(Distortion3DCommon STATIC ${DISTORTION3D_COMMON_HEADERS} ${DISTORTION3D_COMMON_SOURCES})
TARGET_INCLUDE_DIRECTORIES(Distortion3DCommon PUBLIC ${DISTORTION3D_COMMON_INCLUDE_DIRS})
TARGET_LINK_LIBRARIES(Distortion3DCommon Distortion3DMesh ${OpenCV_LIBS})
TARGET_COMPILE_OPTIONS(Distortion3DCommon PRIVATE ${WARNING_FLAGS})
SET_TARGET_PROPERTIES(Distortion3DCommon PROPERTIES POSITION_INDEPENDENT_CODE ON) #COMPILE_FLAGS "-fPIC")
SET_TARGET_PROPERTIES(Distortion3DCommon PROPERTIES CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )
IF(BUILD_WITH_OSMESA)
  TARGET_LINK_LIBRARIES(Distortion3DCommon Distortion3DMesh VertexCacheOptimizer ${OpenCV_LIBS})
  TARGET_COMPILE_DEFINITIONS(Distortion3DCommon PUBLIC USE_NATIVE_OSMESA=1)
  TARGET_LINK_LIBRARIES(Distortion3DCommon GLAD_GL)
ELSE()
  IF(${CMAKE_SYSTEM_NAME} MATCHES "Windows")
    TARGET_LINK_LIBRARIES(Distortion3DCommon GLAD_GL)
  ENDIF()

ENDIF()




IF(BUILD_WITH_OSMESA)

  SET(DISTORTION3D_HEADERS
      ./src/GLRenderer.hpp
      ./src/OSMesaLibrary.h
      )

  SET(DISTORTION3D_SOURCES
  ./src/GLRenderer.cpp
  )

  SET(SRCS ${DISTORTION3D_HEADERS} ${DISTORTION3D_SOURCES} )

  SET(DISTORTION3D_INCLUDE_DIRS "${DISTORTION3D_COMMON_INCLUDE_DIRS}" ${GLFW_DIR}/deps/)

  ADD_LIBRARY(Distortion3D STATIC ${SRCS})
  TARGET_INCLUDE_DIRECTORIES(Distortion3D PUBLIC ${DISTORTION3D_INCLUDE_DIRS})
  TARGET_COMPILE_OPTIONS(Distortion3D PRIVATE ${WARNING_FLAGS})
  TARGET_LINK_LIBRARIES(Distortion3D glfw GLAD_GL Distortion3DCommon)
  SET_TARGET_PROPERTIES(Distortion3D PROPERTIES CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
    )
  SET_TARGET_PROPERTIES(Distortion3D PROPERTIES POSITION_INDEPENDENT_CODE ON) #COMPILE_FLAGS "-fPIC")

ENDIF()
