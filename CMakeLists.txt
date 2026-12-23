#B: was 3.16, while the python wrapper needs 3.18 (Development.Module of
# FindPython). Qt 6 checks the version it needs itself (3.25 for 6.12).
cmake_minimum_required(VERSION 3.18)

# CMP0048 (project() manages the VERSION variables), CMP0054 (if() only
# interprets unquoted arguments as variables) and CMP0063 (the visibility
# properties are honoured for every target type) were set to NEW here, each
# guarded by IF(POLICY ...). They were introduced in CMake 3.0, 3.1 and 3.3,
# so the minimum above already gives all three.

FIND_PROGRAM(CCACHE_PROGRAM ccache)
IF(CCACHE_PROGRAM)
  SET_PROPERTY(GLOBAL PROPERTY RULE_LAUNCH_COMPILE "${CCACHE_PROGRAM}")
  message(STATUS "Using ccache for building")
ENDIF(CCACHE_PROGRAM)


#The version of the project: of the CMake package the degradation library
#installs (cf. cmake/DocCreatorConfig.cmake.in) and of the python module.
PROJECT(DocCreator VERSION 1.2.0)

#where "make install" puts libraries, headers and package files
INCLUDE(GNUInstallDirs)
SET( CMAKE_COLOR_MAKEFILE ON )
#SET( CMAKE_VERBOSE_MAKEFILE ON )

# Baseline C++ standard for every target in the project (Qt6 requires at
# least C++17; we align the rest of the tree on the same standard).
IF(NOT DEFINED CMAKE_CXX_STANDARD)
  SET(CMAKE_CXX_STANDARD 17)
ENDIF()
SET(CMAKE_CXX_STANDARD_REQUIRED YES)
SET(CMAKE_CXX_EXTENSIONS OFF)


#CMake 2.8.12 & up.
# Cf http://www.kitware.com/blog/home/post/510
# enable @rpath in the install name for any shared library being built
# note: it is planned that a future version of CMake will enable this by default
SET(CMAKE_MACOSX_RPATH 1)

#The installed programs find the shared libraries they use (Qt, OpenCV,
#tesseract...) where the build found them, when that is not a directory of
#the system: they run where they are installed, on the machine of the build.
#The libraries of DocCreator are static: none is installed for them to find.
#A copy for another machine is made by the bundlers (bundlers/, windeployqt,
#the flatpak, the wheels), which give it the libraries and set the paths to
#them. A packager whose libraries are elsewhere sets it OFF.
#B: each program had its own install RPATH: @loader_path/../lib, where
# nothing is installed, and which Linux does not know ($ORIGIN there); the
# one of DocCreator also listed two variables that were never set, before
# they were set. DocCreatorMakeFont, which had only it, did not start once
# installed (it did not find Qt).
IF(NOT DEFINED CMAKE_INSTALL_RPATH_USE_LINK_PATH)
  SET(CMAKE_INSTALL_RPATH_USE_LINK_PATH ON)
ENDIF()



#B: the version was written a second time here (1.2, while the project
# is 1.2.0), and in other places: 1.2.1 would have made the installer of
# 1.2. Everything takes the version of the project.
SET(DocCreatorMajorVersion ${PROJECT_VERSION_MAJOR})
SET(DocCreatorMinorVersion ${PROJECT_VERSION_MINOR})
SET(DocCreatorVersion "${PROJECT_VERSION}")


####################################################################
## Set build_type if not set


IF (NOT CMAKE_BUILD_TYPE)
  SET(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING "Choose the type of build, options are: None Debug Release RelWithDebInfo MinSizeRel." FORCE)
ENDIF()



########################################################################

SET(CMAKE_MODULE_PATH  "${CMAKE_SOURCE_DIR}/cmake/Modules;${CMAKE_MODULE_PATH}" )

########################################################################

CONFIGURE_FILE("${CMAKE_CURRENT_SOURCE_DIR}/cmake_uninstall.cmake.in" "${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake" IMMEDIATE @ONLY)
ADD_CUSTOM_TARGET(uninstall COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake VERBATIM)


########################################################################



SET(DOCCREATOR_OPENCV_COMPONENTS core imgproc highgui photo)
FIND_PACKAGE(OpenCV REQUIRED ${DOCCREATOR_OPENCV_COMPONENTS})
if( OpenCV_FOUND )
  if (OpenCV_VERSION VERSION_GREATER 3.0)
    #the installed package asks for the same components, cf. below
    SET(DOCCREATOR_OPENCV_COMPONENTS core imgproc highgui imgcodecs photo)
    if (OpenCV_VERSION VERSION_GREATER_EQUAL 5.0)
      #OpenCV 5 moved minAreaRect, boundingRect, getAffineTransform... from imgproc to geometry
      list(APPEND DOCCREATOR_OPENCV_COMPONENTS geometry)
    endif()
    FIND_PACKAGE(OpenCV QUIET REQUIRED ${DOCCREATOR_OPENCV_COMPONENTS})
  else()
    message(STATUS "Found OpenCV: ${OpenCV_DIR} (found version \"${OpenCV_VERSION}\")")
  endif()
  list( APPEND ThirdParty_LIBS ${OpenCV_LIBS} )
  #the second FIND_PACKAGE() above adds its libraries to those of the first
  list( REMOVE_DUPLICATES ThirdParty_LIBS )
endif( OpenCV_FOUND )



########################################################################
### Hide some variables
IF(APPLE)
  MARK_AS_ADVANCED(CMAKE_OSX_ARCHITECTURES)
  MARK_AS_ADVANCED(CMAKE_OSX_DEPLOYMENT_TARGET)
  MARK_AS_ADVANCED(CMAKE_OSX_SYSROOT)
ENDIF(APPLE)

########################################################################

SET(CMAKE_CXX_VISIBILITY_PRESET hidden)


#B: MSVC was recognized by the build tool (msdev, devenv or nmake), which
# is neither Ninja nor MSBuild: with CMP0092, CMake no longer adds /W3
# either, and MSVC compiled at /W1. AppleClang was not recognized at all.
IF(MSVC)
  SET(WARNING_FLAGS /W4)
ELSEIF("${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU"
    OR "${CMAKE_CXX_COMPILER_ID}" MATCHES "Clang"
    OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Intel")
  SET(WARNING_FLAGS -Wall -Wextra)
ENDIF()


########################################################################
## Sanitisers

SET(SANITIZER "none" CACHE STRING
  "Build with a sanitiser: none, address, undefined, address+undefined, thread, leak")
SET_PROPERTY(CACHE SANITIZER PROPERTY STRINGS
  none address undefined address+undefined thread leak)

# The flags go on every target of the tree, compiling and linking, which is
# what the sanitisers require. AddressSanitizer and ThreadSanitizer cannot
# be combined, hence one value and not a list of options.
IF(NOT SANITIZER STREQUAL "none")
  IF(NOT ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU"
        OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang"
        OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "AppleClang"))
    MESSAGE(FATAL_ERROR "SANITIZER=${SANITIZER} needs gcc or clang, not ${CMAKE_CXX_COMPILER_ID}")
  ENDIF()

  IF(SANITIZER STREQUAL "address")
    SET(SANITIZER_FLAGS -fsanitize=address)
  ELSEIF(SANITIZER STREQUAL "undefined")
    SET(SANITIZER_FLAGS -fsanitize=undefined)
  ELSEIF(SANITIZER STREQUAL "address+undefined")
    SET(SANITIZER_FLAGS -fsanitize=address,undefined)
  ELSEIF(SANITIZER STREQUAL "thread")
    SET(SANITIZER_FLAGS -fsanitize=thread)
  ELSEIF(SANITIZER STREQUAL "leak")
    SET(SANITIZER_FLAGS -fsanitize=leak)
  ELSE()
    MESSAGE(FATAL_ERROR "SANITIZER=${SANITIZER} is not one of: none address undefined address+undefined thread leak")
  ENDIF()

  # B: the -fsanitize=undefined of Apple clang leaves out vptr, which gcc
  # and the clang of Linux include: a downcast to a type the object was not
  # (in GraphicsPageItem) was reported by the Linux job only.
  IF(SANITIZER MATCHES "undefined" AND CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
    LIST(APPEND SANITIZER_FLAGS -fsanitize=vptr)
  ENDIF()

  # -fno-omit-frame-pointer and -g for readable stacks, -O1 so that the
  # build stays usable; without -fno-optimize-sibling-calls the frames of
  # the tail calls are missing from them.
  LIST(APPEND SANITIZER_FLAGS
    -fno-omit-frame-pointer -fno-optimize-sibling-calls -g -O1)

  ADD_COMPILE_OPTIONS(${SANITIZER_FLAGS})
  ADD_LINK_OPTIONS(${SANITIZER_FLAGS})

  MESSAGE(STATUS "Building with sanitiser: ${SANITIZER}")
  MESSAGE(STATUS "  suppressions and recommended options: cmake/sanitizers/README.txt")
ENDIF()

########################################################################
## Coverage

# B: -fprofile-arcs -ftest-coverage used to be added to every gcc Debug
# build with tests, and nothing read what they produce. They are now asked
# for, and the "coverage" target turns them into a report.
OPTION(ENABLE_COVERAGE "Instrument the build for gcov, and add a 'coverage' target that runs the tests and writes a report (needs gcc, gcovr and BUILD_TESTING)" OFF)

IF(ENABLE_COVERAGE)
  IF(NOT "${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU")
    MESSAGE(FATAL_ERROR "ENABLE_COVERAGE needs gcc, whose gcov the report is made with, not ${CMAKE_CXX_COMPILER_ID}")
  ENDIF()
  IF(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    MESSAGE(WARNING "ENABLE_COVERAGE with CMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}: optimisations inline and move code, and the lines counted are then not the lines written. Use -DCMAKE_BUILD_TYPE=Debug.")
  ENDIF()

  # --coverage is -fprofile-arcs -ftest-coverage when compiling, and links
  # the gcov runtime when linking. On every target of the tree; not on
  # leptonica and tesseract, which are separate projects.
  # -fprofile-update=atomic: the degradations run on several threads, and
  # counters updated without it race, which gcov then reads as negative
  # counts (gcc bug 68080) and gcovr refuses.
  ADD_COMPILE_OPTIONS(--coverage -fprofile-update=atomic)
  ADD_LINK_OPTIONS(--coverage)

  MESSAGE(STATUS "Building with coverage instrumentation: 'make coverage' writes the report")
ENDIF()

# Turns the misuse of QList::at() and std::vector::operator[] into a clean
# abort instead of an out-of-bounds read. Debug only: it costs a bounds
# check on every access.
IF("${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU"
    OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
  ADD_COMPILE_DEFINITIONS($<$<CONFIG:Debug>:_GLIBCXX_ASSERTIONS>)
ENDIF()



OPTION(BUILD_ONLY_DEGRADATIONS "Build only degradations library" OFF)
if (NOT BUILD_ONLY_DEGRADATIONS)
  message(STATUS "Build only degradations DISABLED (you can build only degradations library with '-DBUILD_ONLY_DEGRADATIONS=ON' cmake option)")
endif (NOT BUILD_ONLY_DEGRADATIONS)


IF(NOT BUILD_ONLY_DEGRADATIONS)
  set(CMAKE_AUTOMOC ON)
  set(CMAKE_AUTORCC ON)
  set(CMAKE_AUTOUIC ON)
  #B: Qt 6 was looked for with all the components, but not REQUIRED: when
  # one of them was missing, Qt 5 was silently used instead. Qt 6 is used
  # when it is there, and must then be complete. DOCCREATOR_QT_VERSION=5
  # chooses Qt 5 even when Qt 6 is installed.
  SET(DOCCREATOR_QT_VERSION "" CACHE STRING "Major version of Qt to use: 6, 5, or empty for Qt 6 if found, else Qt 5")
  IF(NOT DOCCREATOR_QT_VERSION STREQUAL "5")
    IF(DOCCREATOR_QT_VERSION STREQUAL "6")
      FIND_PACKAGE(Qt6 REQUIRED COMPONENTS Core)
    ELSE()
      FIND_PACKAGE(Qt6 QUIET COMPONENTS Core)
    ENDIF()
  ENDIF()
  IF(Qt6_FOUND)
    FIND_PACKAGE(Qt6 REQUIRED COMPONENTS Widgets Xml PrintSupport OpenGL OpenGLWidgets Network Concurrent) #XmlPatterns
  ENDIF()
  if (NOT Qt6_FOUND)
    FIND_PACKAGE(Qt5 REQUIRED COMPONENTS Widgets Xml XmlPatterns PrintSupport OpenGL Network Concurrent)
    SET(QT_LIBRARIES Qt5::Core Qt5::Widgets Qt5::Xml Qt5::XmlPatterns Qt5::PrintSupport Qt5::OpenGL Qt5::Network Qt5::Concurrent)
    SET(QT_VERSION_MAJOR 5)
  else()
    SET(QT_LIBRARIES Qt6::Core Qt6::Widgets Qt6::Xml Qt6::PrintSupport Qt6::OpenGL Qt6::OpenGLWidgets Qt6::Network Qt6::Concurrent) #Qt6::XmlPatterns
    SET(QT_VERSION_MAJOR 6)
  endif()
  message(STATUS "Found Qt${QT_VERSION_MAJOR}")

ENDIF()

OPTION(BUILD_OTHER_PROGS "Build other programs than DocCreator" OFF)
if (NOT BUILD_OTHER_PROGS)
  message(STATUS "Build other programs DISABLED (you can activate other programs build with '-DBUILD_OTHER_PROGS=ON' cmake option)")
endif (NOT BUILD_OTHER_PROGS)

OPTION(BUILD_OTHER_PROGS_3D "Build 3D programs" OFF)
if (NOT BUILD_OTHER_PROGS_3D)
  message(STATUS "Build other 3D programs DISABLED (you can activate other 3D programs build with '-DBUILD_OTHER_PROGS_3D=ON' cmake option)")
endif (NOT BUILD_OTHER_PROGS_3D)


OPTION(BUILD_PYTHON_WRAPPER "Build python wrapper" OFF)
OPTION(PYTHON_TESTS_REQUIRED "With BUILD_PYTHON_WRAPPER and BUILD_TESTING: stop the configuration when the python tests cannot run (no pytest or numpy), instead of skipping them" OFF)

OPTION(BUILD_TESTING "Build tests" OFF)

OPTION(BUILD_FUZZERS "Build the libFuzzer targets of fuzz/ (needs clang)" OFF)
# The fuzz targets steer by the code coverage of what they call, which is
# in the libraries: those have to be instrumented too, without the
# libFuzzer main(), which only the targets link.
# B: without this, only the few lines of each fuzz_*.cpp were
# instrumented, and the fuzzers mutated blind -- fuzz_brs reached 32 edges.
IF(BUILD_FUZZERS)
  ADD_COMPILE_OPTIONS(-fsanitize=fuzzer-no-link)
ENDIF()

if (BUILD_TESTING)
  ENABLE_TESTING()
  include(CTest)
  message(STATUS "Build test files ENABLED")

  #Add a "runTests" target to print tests outputs on failure
  IF(CMAKE_CONFIGURATION_TYPES)
    ADD_CUSTOM_TARGET(runTests COMMAND ${CMAKE_CTEST_COMMAND} --force-new-ctest-process --output-on-failure --build-config "$<CONFIGURATION>")
  ELSE(CMAKE_CONFIGURATION_TYPES)
    ADD_CUSTOM_TARGET(runTests COMMAND ${CMAKE_CTEST_COMMAND} --force-new-ctest-process --output-on-failure)
  ENDIF(CMAKE_CONFIGURATION_TYPES)

  if (CMAKE_COMPILER_IS_GNUCXX)
    SET(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -O0 -Wall -Wextra -pedantic -W -Wshadow -Wunused-variable -Wunused-parameter -Wunused-function -Wunused  -Wno-long-long -Wno-system-headers -Wno-deprecated -Woverloaded-virtual -Wwrite-strings")
  endif(CMAKE_COMPILER_IS_GNUCXX)
  if (CMAKE_COMPILER_IS_GNUCC)
    SET(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} -g -O0 -Wall -Wextra -W -Wno-long-long -pedantic")
  endif (CMAKE_COMPILER_IS_GNUCC)
else (BUILD_TESTING)
  message(STATUS "Build test files DISABLED (you can activate unit tests with '-DBUILD_TESTING=ON' cmake option)")
endif (BUILD_TESTING)


IF(BUILD_TESTING)
  ADD_SUBDIRECTORY(${PROJECT_SOURCE_DIR}/thirdparty/catch)
ENDIF()

SET(FRAMEWORK_PATH ${PROJECT_SOURCE_DIR}/framework)
SET(FRAMEWORK_INCLUDE_DIRS ${FRAMEWORK_PATH}/src) #for framwork_global.h

SET(DEGRADATIONS_PATH ${PROJECT_SOURCE_DIR}/framework/src/Degradations)

ADD_SUBDIRECTORY(${DEGRADATIONS_PATH})

ADD_SUBDIRECTORY(tools)

IF(NOT BUILD_ONLY_DEGRADATIONS)

  SET(LIPSUM4QT_PATH ${PROJECT_SOURCE_DIR}/libs/Lipsum4Qt)
  SET(LIPSUM4QT_INCLUDE_DIRS ${LIPSUM4QT_PATH}/src)
  SET(Lipsum4Qt_LIBRARIES Lipsum4Qt)

  SET(FRAMEWORK_LIBRARIES DocCreatorFramework)
  SET(DocCreator_LIBRARIES DocCreatorFramework)

  SET(SOFTWARE_PATH ${PROJECT_SOURCE_DIR}/software)


  ADD_SUBDIRECTORY(${LIPSUM4QT_PATH})
  ADD_SUBDIRECTORY(${FRAMEWORK_PATH})

  ADD_SUBDIRECTORY(${SOFTWARE_PATH})

  ADD_SUBDIRECTORY(bundlers)

ENDIF(NOT BUILD_ONLY_DEGRADATIONS)

if (BUILD_PYTHON_WRAPPER)
  add_subdirectory (wrapper/python)
endif(BUILD_PYTHON_WRAPPER)

if (BUILD_TESTING)
  add_subdirectory (${PROJECT_SOURCE_DIR}/tests)
endif (BUILD_TESTING)

IF(ENABLE_COVERAGE)
  IF(NOT BUILD_TESTING)
    MESSAGE(FATAL_ERROR "ENABLE_COVERAGE needs BUILD_TESTING=ON: the report is of what the tests run")
  ENDIF()
  FIND_PROGRAM(GCOVR_EXECUTABLE gcovr)
  IF(NOT GCOVR_EXECUTABLE)
    MESSAGE(FATAL_ERROR "ENABLE_COVERAGE needs gcovr (https://gcovr.com, 'pip install gcovr' or the distribution's package)")
  ENDIF()
  #the gcov of the compiler: another version's misreads the counters
  GET_FILENAME_COMPONENT(COMPILER_DIR ${CMAKE_CXX_COMPILER} DIRECTORY)
  STRING(REGEX MATCH "[0-9]+" COMPILER_MAJOR "${CMAKE_CXX_COMPILER_VERSION}")
  FIND_PROGRAM(GCOV_EXECUTABLE NAMES gcov-${COMPILER_MAJOR} gcov HINTS ${COMPILER_DIR})
  IF(NOT GCOV_EXECUTABLE)
    MESSAGE(FATAL_ERROR "ENABLE_COVERAGE needs gcov")
  ENDIF()
  CMAKE_HOST_SYSTEM_INFORMATION(RESULT COVERAGE_JOBS QUERY NUMBER_OF_LOGICAL_CORES)

  ADD_CUSTOM_TARGET(coverage
    COMMAND ${CMAKE_COMMAND}
            -DSOURCE_DIR=${PROJECT_SOURCE_DIR}
            -DBINARY_DIR=${PROJECT_BINARY_DIR}
            -DGCOVR=${GCOVR_EXECUTABLE}
            -DGCOV=${GCOV_EXECUTABLE}
            -DCTEST=${CMAKE_CTEST_COMMAND}
            -DJOBS=${COVERAGE_JOBS}
            -P ${PROJECT_SOURCE_DIR}/cmake/coverage/Coverage.cmake
    WORKING_DIRECTORY ${PROJECT_BINARY_DIR}
    COMMENT "Running the tests and writing the coverage report"
    USES_TERMINAL)
ENDIF()

if (BUILD_FUZZERS)
  add_subdirectory (${PROJECT_SOURCE_DIR}/fuzz)
endif (BUILD_FUZZERS)

# The CMake package of the degradation library, so that a project outside
# this tree can, once "make install" has run:
#   find_package(DocCreator REQUIRED COMPONENTS Degradations)
#   target_link_libraries(myprog PRIVATE DocCreator::Degradations)
# and of the framework, when it is built (component Framework, target
# DocCreator::Framework).
# The 3D distortion with OSMesa needs libraries that are not installed: the
# package is not made then.
IF(BUILD_WITH_OSMESA)
  MESSAGE(STATUS "DocCreator CMake package DISABLED: the 3D distortion with OSMesa needs libraries that are not installed")
ELSE()
  INCLUDE(CMakePackageConfigHelpers)
  SET(DOCCREATOR_INSTALL_CMAKEDIR ${CMAKE_INSTALL_LIBDIR}/cmake/DocCreator)
  INSTALL(EXPORT DocCreatorTargets
    NAMESPACE DocCreator::
    DESTINATION ${DOCCREATOR_INSTALL_CMAKEDIR}
    COMPONENT Degradations)
  IF(TARGET DocCreatorFramework)
    INSTALL(EXPORT DocCreatorFrameworkTargets
      NAMESPACE DocCreator::
      DESTINATION ${DOCCREATOR_INSTALL_CMAKEDIR}
      COMPONENT Framework)
  ENDIF()
  CONFIGURE_PACKAGE_CONFIG_FILE(${PROJECT_SOURCE_DIR}/cmake/DocCreatorConfig.cmake.in
    ${PROJECT_BINARY_DIR}/DocCreatorConfig.cmake
    INSTALL_DESTINATION ${DOCCREATOR_INSTALL_CMAKEDIR})
  WRITE_BASIC_PACKAGE_VERSION_FILE(${PROJECT_BINARY_DIR}/DocCreatorConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)
  INSTALL(FILES ${PROJECT_BINARY_DIR}/DocCreatorConfig.cmake
    ${PROJECT_BINARY_DIR}/DocCreatorConfigVersion.cmake
    DESTINATION ${DOCCREATOR_INSTALL_CMAKEDIR}
    COMPONENT Degradations)
ENDIF()

# The API documentation, with Doxygen when it is found: "make doc", then
# doc/html/index.html in the build directory. Cf doc/Doxyfile.in.
FIND_PACKAGE(Doxygen QUIET)
IF(DOXYGEN_FOUND)
  CONFIGURE_FILE(${PROJECT_SOURCE_DIR}/doc/Doxyfile.in
                 ${PROJECT_BINARY_DIR}/doc/Doxyfile @ONLY)
  ADD_CUSTOM_TARGET(doc
    COMMAND ${DOXYGEN_EXECUTABLE} ${PROJECT_BINARY_DIR}/doc/Doxyfile
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    COMMENT "Generating the API documentation with Doxygen"
    VERBATIM)
ENDIF()

