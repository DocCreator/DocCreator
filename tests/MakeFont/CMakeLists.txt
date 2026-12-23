add_executable(testMakeFont testMakeFont.cpp)
#its own main(), which makes the QApplication the widgets need
target_link_libraries(testMakeFont DocCreatorMakeFontLib Catch2::Catch2)
set_target_properties(testMakeFont PROPERTIES CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )
doccreator_add_test(testMakeFont makefont)
#no display is needed, and fonts are given (cf DOCCREATOR_TEST_GUI_ENVIRONMENT
#in tests/CMakeLists.txt)
set_tests_properties(testMakeFont PROPERTIES ENVIRONMENT "${DOCCREATOR_TEST_GUI_ENVIRONMENT}")
