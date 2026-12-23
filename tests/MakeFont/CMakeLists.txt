add_executable(testMakeFont testMakeFont.cpp)
#its own main(), which makes the QApplication the widgets need
target_link_libraries(testMakeFont DocCreatorMakeFontLib Catch2::Catch2)
set_target_properties(testMakeFont PROPERTIES CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )
add_test(testMakeFont testMakeFont)
#no display is needed
set_tests_properties(testMakeFont PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
