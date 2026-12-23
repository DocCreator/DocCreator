

SET(TESTS_UTILS_SRC
  testConvertor.cpp
  testConnectedComponentExtraction.cpp
  testImageUtils.cpp
  testObservable.cpp
  testConfigurationManager.cpp
  )

FOREACH(FILE ${TESTS_UTILS_SRC})
  get_filename_component(TRGT ${FILE} NAME_WE)
  add_executable(${TRGT} ${FILE})
  target_include_directories(${TRGT} PRIVATE ${FRAMEWORK_INCLUDE_DIRS} ${CMAKE_CURRENT_BINARY_DIR})
  target_link_libraries (${TRGT} DocCreatorFramework Catch2::Catch2WithMain)
  set_target_properties(${TRGT} PROPERTIES CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
    )
  doccreator_add_test(${TRGT} utils)
ENDFOREACH(FILE)
