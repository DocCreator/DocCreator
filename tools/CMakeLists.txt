
IF(BUILD_OTHER_PROGS)

    #B: the data of the source tree was the only one used: the installed
    # program, run elsewhere, found no data, and silently made no phantom
    # characters, stains, holes nor 3D distortion. It is only the last place
    # searched, cf findDataDirectory() in degradator.cpp.
    SET(DATA_SRC_DIRECTORY ${CMAKE_SOURCE_DIR}/data)
    CONFIGURE_FILE(paths.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/paths.hpp @ONLY)
    
    ADD_EXECUTABLE(DocCreatorDegradator degradator.cpp)
    IF(WIN32)
      #paths in UTF-8, cf cmake/utf8.manifest
      TARGET_SOURCES(DocCreatorDegradator PRIVATE ${CMAKE_SOURCE_DIR}/cmake/utf8.manifest)
    ENDIF()
    TARGET_INCLUDE_DIRECTORIES(DocCreatorDegradator PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
    SET_TARGET_PROPERTIES(DocCreatorDegradator PROPERTIES CXX_STANDARD 17
      CXX_STANDARD_REQUIRED YES
      CXX_EXTENSIONS NO
      )
    TARGET_LINK_LIBRARIES(DocCreatorDegradator DocCreatorDegradations)
    #B: the installed program had no RPATH: it did not find the shared
    # libraries it links (OpenCV, OSMesa) out of the build tree
    SET_TARGET_PROPERTIES(DocCreatorDegradator PROPERTIES INSTALL_RPATH_USE_LINK_PATH TRUE)
    #B: the 3D distortion step tests this macro, which was never defined:
    # it was off even when DocCreator is built with OSMesa
    IF(BUILD_WITH_OSMESA)
      TARGET_COMPILE_DEFINITIONS(DocCreatorDegradator PRIVATE BUILD_WITH_OSMESA=1)
    ENDIF()

    #B: ${PROGNAME}, which is only set later, in software/DocCreator: the
    # rule read install(TARGETS RUNTIME ...), and installed nothing
    IF(UNIX)
      install(TARGETS DocCreatorDegradator RUNTIME DESTINATION bin)
    ENDIF(UNIX)
    IF(WIN32)
      INSTALL(TARGETS DocCreatorDegradator RUNTIME DESTINATION programs COMPONENT applications)
    ENDIF(WIN32)

    #The data that the program reads, where findDataDirectory() looks for it
    #(<prefix>/share/DocCreator/data). The whole data directory is installed
    #by software/DocCreator, which is not built with the degradations alone.
    IF(BUILD_ONLY_DEGRADATIONS)
      SET(DEGRADATOR_DATA_DESTINATION share/DocCreator/data)
      INSTALL(DIRECTORY ${DATA_SRC_DIRECTORY}/Image/phantomPatterns
	${DATA_SRC_DIRECTORY}/Image/holePatterns
	DESTINATION ${DEGRADATOR_DATA_DESTINATION}/Image)
      INSTALL(DIRECTORY ${DATA_SRC_DIRECTORY}/Image/stainImages/images
	DESTINATION ${DEGRADATOR_DATA_DESTINATION}/Image/stainImages)
      IF(BUILD_WITH_OSMESA)
	#only the meshes, cf isMeshFile() in degradator.cpp
	INSTALL(DIRECTORY ${DATA_SRC_DIRECTORY}/Mesh/
	  DESTINATION ${DEGRADATOR_DATA_DESTINATION}/Mesh
	  FILES_MATCHING PATTERN "*.brs" PATTERN "*.obj"
	  PATTERN "Background" EXCLUDE)
      ENDIF()
    ENDIF()


    #convertOF reads and writes fonts, with the framework: it is not built
    #with the degradations alone. (The framework is added after this
    #directory, so its target cannot be tested for here.)
    IF(NOT BUILD_ONLY_DEGRADATIONS)
      ADD_EXECUTABLE(convertOF convertOF.cpp)
      TARGET_LINK_LIBRARIES(convertOF DocCreatorFramework)
      SET_TARGET_PROPERTIES(convertOF PROPERTIES CXX_STANDARD 17
	CXX_STANDARD_REQUIRED YES
	CXX_EXTENSIONS NO
	)
    ENDIF()
    
ENDIF()



IF(BUILD_OTHER_PROGS_3D)

  ADD_EXECUTABLE(convertBRSOBJ convertBRSOBJ.cpp)
  TARGET_LINK_LIBRARIES(convertBRSOBJ Distortion3DMesh)
  SET_TARGET_PROPERTIES(convertBRSOBJ PROPERTIES CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
    )

  ADD_EXECUTABLE(cleanMesh cleanMesh.cpp)
  TARGET_LINK_LIBRARIES(cleanMesh Distortion3DMesh)
  SET_TARGET_PROPERTIES(cleanMesh PROPERTIES CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
    )

  ADD_EXECUTABLE(removeTexCoords removeTexCoords.cpp)
  TARGET_LINK_LIBRARIES(removeTexCoords Distortion3DMesh)
  SET_TARGET_PROPERTIES(removeTexCoords PROPERTIES CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
    )

ENDIF(BUILD_OTHER_PROGS_3D)
