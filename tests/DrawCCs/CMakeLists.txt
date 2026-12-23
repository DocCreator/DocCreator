add_executable(testDrawCCs testDrawCCs.cpp)
target_link_libraries(testDrawCCs DrawCCsLib Catch2::Catch2WithMain)
set_target_properties(testDrawCCs PROPERTIES CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  )
doccreator_add_test(testDrawCCs drawccs)
