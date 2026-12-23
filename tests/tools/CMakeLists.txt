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
  doccreator_test_properties(testDegradatorData tools)
  #what it writes
  ADD_TEST(NAME testDegradatorOutput
    COMMAND ${CMAKE_COMMAND}
            -DDEGRADATOR=$<TARGET_FILE:DocCreatorDegradator>
            -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/degradatorOutput
            -DSOURCE_DATA_DIR=${CMAKE_SOURCE_DIR}/data
            -P ${CMAKE_CURRENT_SOURCE_DIR}/testDegradatorOutput.cmake)
  doccreator_test_properties(testDegradatorOutput tools)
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
    doccreator_test_properties(test_${_tool}_exitStatus tools)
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
  doccreator_test_properties(test_convertOF_exitStatus tools)
ENDIF()

#What the conversion tools write (cf testMeshTools.cmake and
#testConvertOF.cmake): the mesh tools are built together
IF(TARGET convertBRSOBJ AND TARGET cleanMesh AND TARGET removeTexCoords)
  ADD_TEST(NAME testMeshTools
    COMMAND ${CMAKE_COMMAND}
            -DCONVERT=$<TARGET_FILE:convertBRSOBJ>
            -DCLEAN=$<TARGET_FILE:cleanMesh>
            -DREMOVE_TEXCOORDS=$<TARGET_FILE:removeTexCoords>
            -DINPUT=${CMAKE_SOURCE_DIR}/data/Mesh/PlaneRegular.brs
            -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/meshTools
            -P ${CMAKE_CURRENT_SOURCE_DIR}/testMeshTools.cmake)
  doccreator_test_properties(testMeshTools tools)
ENDIF()
IF(TARGET convertOF)
  ADD_TEST(NAME testConvertOF
    COMMAND ${CMAKE_COMMAND}
            -DTOOL=$<TARGET_FILE:convertOF>
            -DINPUT=${CMAKE_SOURCE_DIR}/data/font/BMTcomplete.bof
            -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/convertOF
            -P ${CMAKE_CURRENT_SOURCE_DIR}/testConvertOF.cmake)
  doccreator_test_properties(testConvertOF tools)
ENDIF()
