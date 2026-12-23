
SET(TESTS_MESH_SRC
  testMesh.cpp
  testBRS.cpp
  testCheckEdges.cpp
  testOBJ.cpp
  )

FOREACH(FILE ${TESTS_MESH_SRC})
  get_filename_component(TRGT ${FILE} NAME_WE)
  add_executable(${TRGT} ${FILE})
  #Distortion3DMesh exports its src/ directory, for Mesh.hpp
  target_link_libraries (${TRGT} Distortion3DMesh IndexBufferCompression Catch2::Catch2WithMain)
  #the index buffer compressor, to build BRS data no writer would
  target_include_directories(${TRGT} PRIVATE ${CMAKE_SOURCE_DIR}/framework/src/Degradations/Distortion3DModel/thirdparty)
  target_compile_definitions(${TRGT} PRIVATE MESH_DATA_DIR="${CMAKE_SOURCE_DIR}/data/Mesh")
  set_target_properties(${TRGT} PROPERTIES CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
    )
  doccreator_add_test(${TRGT} mesh)
ENDFOREACH(FILE)
#brs.cpp in each variant of the BRS format (cf brs.cpp): the library has
#the default one only, and the others were not even compiled
SET(_brs_source ${CMAKE_SOURCE_DIR}/framework/src/Degradations/Distortion3DModel/src/brs.cpp)
FOREACH(_variant default noLZHAM noIndexCompression noLZHAMnoIndexCompression)
  SET(TRGT testBRS_${_variant})
  add_executable(${TRGT} testBRSVariants.cpp ${_brs_source})
  target_link_libraries(${TRGT} Distortion3DMesh IndexBufferCompression Catch2::Catch2WithMain)
  target_include_directories(${TRGT} PRIVATE
    ${CMAKE_SOURCE_DIR}/framework/src/Degradations/Distortion3DModel/thirdparty
    ${LZHAM_INCLUDE_DIR})
  target_compile_definitions(${TRGT} PRIVATE MESH_DATA_DIR="${CMAKE_SOURCE_DIR}/data/Mesh")
  IF(_variant MATCHES "noLZHAM")
    target_compile_definitions(${TRGT} PRIVATE BRS_NO_LZHAM)
  ENDIF()
  IF(_variant MATCHES "noIndexCompression")
    target_compile_definitions(${TRGT} PRIVATE BRS_NO_INDEXBUFFERCOMPRESSION)
  ENDIF()
  set_target_properties(${TRGT} PROPERTIES CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
    )
  doccreator_add_test(${TRGT} mesh)
ENDFOREACH()

#the check of the edges was quadratic: 16 s for 180,000 triangles, much
#more for the 500,000 of this test
set_tests_properties(testCheckEdges PROPERTIES TIMEOUT 60)
