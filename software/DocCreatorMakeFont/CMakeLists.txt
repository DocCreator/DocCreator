cmake_minimum_required(VERSION 3.16)

# Set version variables to empty if not specified in project() call.
IF(POLICY CMP0048)
  CMAKE_POLICY(SET CMP0048 NEW)
ENDIF(POLICY CMP0048)

# Honor visibility properties for all target types. [Policy introduced in cmake 3.3]
IF(POLICY CMP0063)
  CMAKE_POLICY(SET CMP0063 NEW)
ENDIF(POLICY CMP0063)

PROJECT(DocCreatorMakeFont)
SET( CMAKE_COLOR_MAKEFILE ON )
SET( CMAKE_VERBOSE_MAKEFILE ON )


SET(sources
  main.cpp
  )

SET( PROGNAME DocCreatorMakeFont )

SET(EXTRA_LIBS  ${QT_LIBRARIES} ${Lipsum4Qt_LIBRARIES} ${DocCreator_LIBRARIES} ${OpenCV_LIBS})

#the window and the making of the font, in a library that the tests
#(tests/MakeFont) link too
ADD_LIBRARY(DocCreatorMakeFontLib STATIC
  MainWindow.cpp MainWindow.hpp
  CharacterWidget.cpp CharacterWidget.hpp
  MakeFont.hpp Range.hpp)
TARGET_INCLUDE_DIRECTORIES(DocCreatorMakeFontLib PUBLIC ${LIPSUM4QT_INCLUDE_DIRS} ${FRAMEWORK_INCLUDE_DIRS} ${CMAKE_CURRENT_SOURCE_DIR})
TARGET_LINK_LIBRARIES(DocCreatorMakeFontLib PUBLIC ${EXTRA_LIBS})
TARGET_COMPILE_OPTIONS(DocCreatorMakeFontLib PRIVATE ${WARNING_FLAGS})
SET_TARGET_PROPERTIES(DocCreatorMakeFontLib PROPERTIES CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )

ADD_EXECUTABLE(${PROGNAME} ${sources})
TARGET_COMPILE_OPTIONS(${PROGNAME} PRIVATE ${WARNING_FLAGS})
SET_TARGET_PROPERTIES(${PROGNAME} PROPERTIES CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )
TARGET_LINK_LIBRARIES(${PROGNAME} DocCreatorMakeFontLib ${EXTRA_LIBS})

# the install RPATH for bar to find foo in the install tree.
# if the install RPATH is not provided, the install bar will have none
SET_TARGET_PROPERTIES(${PROGNAME} PROPERTIES INSTALL_RPATH "@loader_path/../lib")


IF(UNIX)
  install(TARGETS ${PROGNAME} RUNTIME DESTINATION bin)
ENDIF(UNIX)
IF(WIN32)
  INSTALL(TARGETS ${PROGNAME} RUNTIME DESTINATION programs COMPONENT applications)
ENDIF(WIN32)

