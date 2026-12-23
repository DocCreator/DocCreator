add_executable(testApp testApp.cpp)
#its own main(), which makes the QApplication the widgets need
target_link_libraries(testApp DocCreatorApp Catch2::Catch2)
#the headers uic generated for the library (ui_*.h), that its headers include
get_target_property(_app_binary_dir DocCreatorApp BINARY_DIR)
get_property(_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
IF(_multi_config)
  target_include_directories(testApp PRIVATE ${_app_binary_dir}/DocCreatorApp_autogen/include_$<CONFIG>)
ELSE()
  target_include_directories(testApp PRIVATE ${_app_binary_dir}/DocCreatorApp_autogen/include)
ENDIF()
set_target_properties(testApp PROPERTIES CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )
#the language models of tesseract: those configure downloads when it is
#built, those found with it otherwise
target_compile_definitions(testApp PRIVATE TESSDATA_TEST_DIR="${DOCCREATOR_TESSDATA_DIR}")
#the data of the sources (hole patterns...)
target_compile_definitions(testApp PRIVATE DATA_TEST_DIR="${CMAKE_SOURCE_DIR}/data")
doccreator_add_test(testApp app)
#no display is needed, and fonts are given (cf DOCCREATOR_TEST_GUI_ENVIRONMENT
#in tests/CMakeLists.txt)
set_tests_properties(testApp PROPERTIES ENVIRONMENT "${DOCCREATOR_TEST_GUI_ENVIRONMENT}")
