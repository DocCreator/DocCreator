

# libFuzzer is a clang feature: -fsanitize=fuzzer brings in both the driver
# (which provides main()) and the coverage instrumentation. There is no
# equivalent in gcc.
IF(NOT ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang"
      OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "AppleClang"))
  MESSAGE(FATAL_ERROR "BUILD_FUZZERS=ON needs clang, not ${CMAKE_CXX_COMPILER_ID}. Cf fuzz/README.txt")
ENDIF()

# A fuzz target without a sanitiser finds only the crashes that happen to
# be fatal, which is most of the point missed.
IF(SANITIZER STREQUAL "none")
  MESSAGE(WARNING "BUILD_FUZZERS=ON without a sanitiser: add -DSANITIZER=address+undefined")
ENDIF()

SET(FUZZ_TARGETS
  fuzz_font.cpp
  fuzz_xmldocument.cpp
  )

FOREACH(FILE ${FUZZ_TARGETS})
  get_filename_component(TRGT ${FILE} NAME_WE)
  ADD_EXECUTABLE(${TRGT} ${FILE})
  TARGET_INCLUDE_DIRECTORIES(${TRGT} PRIVATE ${FRAMEWORK_INCLUDE_DIRS})
  TARGET_LINK_LIBRARIES(${TRGT} DocCreatorFramework ${QT_LIBRARIES})
  TARGET_COMPILE_OPTIONS(${TRGT} PRIVATE -fsanitize=fuzzer)
  TARGET_LINK_OPTIONS(${TRGT} PRIVATE -fsanitize=fuzzer)
  SET_TARGET_PROPERTIES(${TRGT} PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
    )
ENDFOREACH(FILE)

# The mesh reader is not Qt code: it links the mesh library only.
ADD_EXECUTABLE(fuzz_brs fuzz_brs.cpp)
TARGET_LINK_LIBRARIES(fuzz_brs Distortion3DMesh)
TARGET_COMPILE_OPTIONS(fuzz_brs PRIVATE -fsanitize=fuzzer)
TARGET_LINK_OPTIONS(fuzz_brs PRIVATE -fsanitize=fuzzer)
SET_TARGET_PROPERTIES(fuzz_brs PROPERTIES
  CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )
LIST(APPEND FUZZ_TARGETS fuzz_brs.cpp)

# The seeds, so that a run starts from inputs the readers accept instead
# of from nothing: seeds_<target>, given to libFuzzer after corpus_<target>,
# where it writes the inputs it keeps (cf README.txt).
# B: the seeds were the fonts of data/font and two meshes of data/Mesh, of
# 80 to 570 KB: libFuzzer cuts an input to -max_len, 64 KB, and the readers
# refused what was left. They are now small files written by make_seeds,
# with the writers of the project, at most FUZZ_MAX_LEN bytes each.
SET(FUZZ_MAX_LEN 65536)

ADD_EXECUTABLE(make_seeds make_seeds.cpp)
TARGET_INCLUDE_DIRECTORIES(make_seeds PRIVATE ${FRAMEWORK_INCLUDE_DIRS}
  ${CMAKE_SOURCE_DIR}/framework/src/Degradations/Distortion3DModel/thirdparty)
TARGET_LINK_LIBRARIES(make_seeds DocCreatorFramework Distortion3DMesh IndexBufferCompression ${QT_LIBRARIES})
SET_TARGET_PROPERTIES(make_seeds PROPERTIES
  CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )

SET(_seeds_stamp ${CMAKE_CURRENT_BINARY_DIR}/seeds.stamp)
ADD_CUSTOM_COMMAND(
  OUTPUT ${_seeds_stamp}
  COMMAND ${CMAKE_COMMAND} -E rm -rf seeds_font seeds_brs
  COMMAND ${CMAKE_COMMAND} -E make_directory seeds_font seeds_brs
  COMMAND make_seeds ${CMAKE_SOURCE_DIR}/data seeds_font seeds_brs ${FUZZ_MAX_LEN}
  COMMAND ${CMAKE_COMMAND} -E touch ${_seeds_stamp}
  DEPENDS make_seeds ${CMAKE_SOURCE_DIR}/data/font/BMTcomplete.bof
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
  COMMENT "Writing the seeds of the fuzz targets"
  VERBATIM)
ADD_CUSTOM_TARGET(fuzz_seeds ALL DEPENDS ${_seeds_stamp})

FILE(COPY ${CMAKE_CURRENT_SOURCE_DIR}/seeds_xmldocument
  DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

FOREACH(_target font brs xmldocument)
  FILE(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/corpus_${_target})
ENDFOREACH()
#the large seeds that the corpora of a previous build hold
FILE(GLOB _old_seeds
  ${CMAKE_CURRENT_BINARY_DIR}/corpus_font/BMTcomplete.bof
  ${CMAKE_CURRENT_BINARY_DIR}/corpus_font/JulesVerne.bof
  ${CMAKE_CURRENT_BINARY_DIR}/corpus_font/manto.bof
  ${CMAKE_CURRENT_BINARY_DIR}/corpus_font/manuscript.bof
  ${CMAKE_CURRENT_BINARY_DIR}/corpus_font/montaigne.bof
  ${CMAKE_CURRENT_BINARY_DIR}/corpus_brs/PlaneRegular.brs
  ${CMAKE_CURRENT_BINARY_DIR}/corpus_brs/PlaneIrregular.brs)
IF(_old_seeds)
  FILE(REMOVE ${_old_seeds})
ENDIF()

# Each target runs once on each of its seeds, without fuzzing: a seed that
# a change of a reader makes crash, or that its writer makes too long, is
# caught by the tests.
IF(BUILD_TESTING)
  FOREACH(_target font brs xmldocument)
    ADD_TEST(NAME fuzzSeeds_${_target}
      COMMAND fuzz_${_target} -runs=0 -max_len=${FUZZ_MAX_LEN}
              ${CMAKE_CURRENT_BINARY_DIR}/seeds_${_target}
      WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    #the time limit and the label of the tests (cf tests/CMakeLists.txt)
    IF(COMMAND doccreator_test_properties)
      doccreator_test_properties(fuzzSeeds_${_target} fuzz)
    ENDIF()
  ENDFOREACH()
ENDIF()

MESSAGE(STATUS "Fuzz targets ENABLED: ${FUZZ_TARGETS}")
