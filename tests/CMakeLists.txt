
#Every test has a time limit, so that one that hangs fails instead of
#blocking the run (ctest waited 1500 s), and a label, the name of its
#directory in lower case, to run a part of them ("ctest -L io").
SET(DOCCREATOR_TEST_TIMEOUT 600 CACHE STRING "Time limit of a test, in seconds")

#The test programs run in a directory of their own, made in the temporary
#directory of the system and removed at their end (cf
#common/testWorkingDirectory.cpp), not in the build directory.
ADD_LIBRARY(DocCreatorTestWorkingDirectory OBJECT common/testWorkingDirectory.cpp)
SET_TARGET_PROPERTIES(DocCreatorTestWorkingDirectory PROPERTIES CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )

#The environment of the tests of the GUI: no display is needed (offscreen).
#B: on Windows, the offscreen platform of Qt takes its fonts from the
#directory fonts of Qt only, which has none: text was drawn with no font
#(testMakeFont failed, the OCR tests of testApp were skipped). The fonts of
#the system are given to it.
SET(DOCCREATOR_TEST_GUI_ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
IF(WIN32 AND DEFINED ENV{WINDIR})
  FILE(TO_CMAKE_PATH "$ENV{WINDIR}/Fonts" _windows_fonts)
  LIST(APPEND DOCCREATOR_TEST_GUI_ENVIRONMENT "QT_QPA_FONTDIR=${_windows_fonts}")
ENDIF()

#doccreator_test_properties(<test> <label>): the time limit and the label of
#the test <test>, added in the current directory
FUNCTION(doccreator_test_properties test label)
  SET_TESTS_PROPERTIES(${test} PROPERTIES
    TIMEOUT ${DOCCREATOR_TEST_TIMEOUT}
    LABELS ${label})
ENDFUNCTION()

#doccreator_add_test(<target> <label>): the test program <target>, run in a
#directory of its own, with the time limit and the label <label>
FUNCTION(doccreator_add_test target label)
  TARGET_SOURCES(${target} PRIVATE $<TARGET_OBJECTS:DocCreatorTestWorkingDirectory>)
  ADD_TEST(NAME ${target} COMMAND ${target})
  doccreator_test_properties(${target} ${label})
ENDFUNCTION()

add_subdirectory(Degradations)

IF(NOT BUILD_ONLY_DEGRADATIONS)
  add_subdirectory(IO)
  add_subdirectory(Layout)
  add_subdirectory(Models)
  add_subdirectory(Utils)
ENDIF()

#the application and the other programs are not built with
#BUILD_ONLY_DEGRADATIONS
IF(TARGET DocCreatorApp)
  add_subdirectory(App)
ENDIF()
IF(TARGET DrawCCsLib)
  add_subdirectory(DrawCCs)
ENDIF()
IF(TARGET DocCreatorMakeFontLib)
  add_subdirectory(MakeFont)
ENDIF()
IF(TARGET DocCreatorDegradator OR TARGET convertBRSOBJ)
  add_subdirectory(tools)
ENDIF()

#Distortion3DMesh is only built when the 3D distortion is
IF(TARGET Distortion3DMesh)
  add_subdirectory(Mesh)
ENDIF()

#DocCreatorPy is only built when the python wrapper is
IF(TARGET DocCreatorPy)
  add_subdirectory(python)
ENDIF()

#The installed CMake package of the degradation library, used by a project
#outside the tree (cf. tests/package). It is not made with OSMesa.
IF(NOT BUILD_WITH_OSMESA)
  #the consumer is compiled and linked as this build is: a library built
  #with a sanitiser, coverage or fuzzing instrumentation needs its runtime
  SET(_package_test_flags ${CMAKE_CXX_FLAGS})
  IF(NOT SANITIZER STREQUAL "none")
    LIST(APPEND _package_test_flags ${SANITIZER_FLAGS})
  ENDIF()
  IF(ENABLE_COVERAGE)
    LIST(APPEND _package_test_flags --coverage)
  ENDIF()
  IF(BUILD_FUZZERS)
    LIST(APPEND _package_test_flags -fsanitize=fuzzer-no-link)
  ENDIF()
  STRING(REPLACE ";" " " _package_test_flags "${_package_test_flags}")

  #the framework too, when it is built
  SET(_package_test_qt_dir "")
  IF(TARGET DocCreatorFramework)
    SET(_package_test_qt_dir "${Qt${QT_VERSION_MAJOR}_DIR}")
  ENDIF()

  ADD_TEST(NAME testInstalledPackage
    COMMAND ${CMAKE_COMMAND}
            -DBINARY_DIR=${PROJECT_BINARY_DIR}
            -DCONSUMER_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/package
            -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/package
            -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
            -DCXX_FLAGS=${_package_test_flags}
            -DBUILD_TYPE=${CMAKE_BUILD_TYPE}
            -DOPENCV_DIR=${OpenCV_DIR}
            -DQT_DIR=${_package_test_qt_dir}
            -DCONFIG=$<CONFIG>
            "-DGENERATOR=${CMAKE_GENERATOR}"
            "-DGENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
            "-DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/package/RunPackageTest.cmake)
  doccreator_test_properties(testInstalledPackage package)
ENDIF()
