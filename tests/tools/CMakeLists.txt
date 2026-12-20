#DocCreatorDegradator finds the data of DocCreator: given with --data, in
#DOCCREATOR_DATA_DIR, or installed with it
ADD_TEST(NAME testDegradatorData
  COMMAND ${CMAKE_COMMAND}
          -DDEGRADATOR=$<TARGET_FILE:DocCreatorDegradator>
          -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/degradatorData
          -DSOURCE_DATA_DIR=${CMAKE_SOURCE_DIR}/data
          -DCOPY_PROGRAM=$<NOT:$<BOOL:${WIN32}>>
          -P ${CMAKE_CURRENT_SOURCE_DIR}/testDegradatorData.cmake)
