#DocCreatorDegradator finds the data of DocCreator: given with --data, in
#DOCCREATOR_DATA_DIR, or installed with it
IF(TARGET DocCreatorDegradator)
  ADD_TEST(NAME testDegradatorData
    COMMAND ${CMAKE_COMMAND}
            -DDEGRADATOR=$<TARGET_FILE:DocCreatorDegradator>
            -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/degradatorData
            -DSOURCE_DATA_DIR=${CMAKE_SOURCE_DIR}/data
            -DCOPY_PROGRAM=$<NOT:$<BOOL:${WIN32}>>
            -P ${CMAKE_CURRENT_SOURCE_DIR}/testDegradatorData.cmake)
ENDIF()

#The exit status of the conversion tools says whether they wrote their
#output (cf testToolExitStatus.cmake)
FOREACH(_tool cleanMesh removeTexCoords convertBRSOBJ)
  IF(TARGET ${_tool})
    ADD_TEST(NAME test_${_tool}_exitStatus
      COMMAND ${CMAKE_COMMAND}
              -DTOOL=$<TARGET_FILE:${_tool}>
              -DINPUT=${CMAKE_SOURCE_DIR}/data/Mesh/PlaneRegular.brs
              -DOUTPUT_EXT=obj
              -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/${_tool}ExitStatus
              -P ${CMAKE_CURRENT_SOURCE_DIR}/testToolExitStatus.cmake)
  ENDIF()
ENDFOREACH()
IF(TARGET convertOF)
  ADD_TEST(NAME test_convertOF_exitStatus
    COMMAND ${CMAKE_COMMAND}
            -DTOOL=$<TARGET_FILE:convertOF>
            -DINPUT=${CMAKE_SOURCE_DIR}/data/font/BMTcomplete.bof
            -DOUTPUT_EXT=of
            -DBAD_INPUT_EXT=txt
            -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/convertOFExitStatus
            -P ${CMAKE_CURRENT_SOURCE_DIR}/testToolExitStatus.cmake)
ENDIF()
