

SET(
  headers_context
  src/context/appcontext.h
  src/context/backgroundcontext.h
  src/context/CurrentRandomDocumentContext.h
  src/context/documentcontext.h
  src/context/fontchangedobservable.h
  src/context/fontcontext.h
  src/context/ifontchangedobserver.h
  )
SET(
  src_context
  src/context/appcontext.cpp
  src/context/backgroundcontext.cpp
  src/context/documentcontext.cpp
  src/context/fontchangedobservable.cpp
  src/context/fontcontext.cpp
  )

SET(
  headers_core
  src/core/configurationmanager.h
  )
SET(
  src_core
  src/core/configurationmanager.cpp
  )

SET(
  headers_iomanager
  src/iomanager/documentfilemanager.h
  src/iomanager/documentloaderdirector.h
  src/iomanager/documentloader.h
  src/iomanager/documentsaverdirector.h
  src/iomanager/documentsaver.h
  src/iomanager/fontfilemanager.h
  src/iomanager/TxtDocumentSaver.hpp
  src/iomanager/xmldocumentloader.h
  src/iomanager/xmldocumentsaver.h
  )
SET(
  src_iomanager
  src/iomanager/documentfilemanager.cpp
  src/iomanager/fontfilemanager.cpp
  src/iomanager/TxtDocumentSaver.cpp
  src/iomanager/xmldocumentloader.cpp
  src/iomanager/xmldocumentsaver.cpp
  )


SET(
  headers_models
  src/models/characterdata.h
  src/models/character.h
  src/models/doc.h
  src/models/font.h
  )
SET(
  src_models
  src/models/characterdata.cpp
  src/models/character.cpp
  src/models/font.cpp
  )

SET(
  headers_models_doc
  src/models/doc/block.h
  src/models/doc/doccharacter.h
  src/models/doc/doccomponentblock.h
  src/models/doc/doccomponent.h
  src/models/doc/docimageblock.h
  src/models/doc/docparagraph.h
  src/models/doc/docstring.h
  src/models/doc/docstyle.h
  src/models/doc/docstylemanager.h
  src/models/doc/doctestblock.h
  src/models/doc/doctextblock.h
  src/models/doc/document.h
  src/models/doc/doczone.h
  src/models/doc/element.h
  src/models/doc/leaf.h
  src/models/doc/node.h
  src/models/doc/nodeofleafs.h
  src/models/doc/nodeofnodes.h
  src/models/doc/page.h
  )
SET(
  src_models_doc
  src/models/doc/block.cpp
  src/models/doc/doccomponentblock.cpp
  src/models/doc/docimageblock.cpp
  src/models/doc/docparagraph.cpp
  src/models/doc/docstring.cpp
  src/models/doc/docstyle.cpp
  src/models/doc/docstylemanager.cpp
  src/models/doc/doctestblock.cpp
  src/models/doc/doctextblock.cpp
  src/models/doc/document.cpp
  src/models/doc/doczone.cpp
  src/models/doc/element.cpp
  src/models/doc/leaf.cpp
  src/models/doc/page.cpp
)  

SET(
  headers_mvc
  src/mvc/icontroller.h
  src/mvc/iview.h
  )

SET(
  headers_patterns
  src/patterns/observable.h
  src/patterns/observer.h
  src/patterns/singleton.h
  )
SET(
  src_patterns
  src/patterns/observable.cpp
  )

SET(
  headers_utils
  src/Utils/connectedcomponentextraction.h
  src/Utils/convertor.h
  src/Utils/ImageUtils.hpp
  )
SET(
  src_utils
  src/Utils/connectedcomponentextraction.cpp
  src/Utils/convertor.cpp
  src/Utils/ImageUtils.cpp
  )

SET(
  headers_global
  src/context.h
  src/core.h
  src/framework_global.h
  src/framework.h
  src/iomanager.h
  src/models.h
  src/mvc.h
  src/patterns.h
  )

SET(
  DocCreatorFramework_sources
  ${src_context} ${src_core} ${src_iomanager} ${src_models} ${src_models_doc} ${src_patterns} ${src_utils}
  )



ADD_LIBRARY(DocCreatorFramework STATIC ${DocCreatorFramework_sources} ${MOC})
#the name a project that uses the installed package links to
ADD_LIBRARY(DocCreator::Framework ALIAS DocCreatorFramework)
TARGET_INCLUDE_DIRECTORIES(DocCreatorFramework PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/DocCreatorFramework>)
TARGET_COMPILE_OPTIONS(DocCreatorFramework PRIVATE ${WARNING_FLAGS})
#B: was ${QT_LIBRARIES}, every module of the application (Widgets, OpenGL,
# Network...): the framework uses QtCore and QtGui (QImage) only, which the
# installed package then needs alone
TARGET_LINK_LIBRARIES(DocCreatorFramework
  Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Gui ${ThirdParty_LIBS} DocCreatorDegradations)
SET_TARGET_PROPERTIES(DocCreatorFramework PROPERTIES
  CXX_STANDARD 17
  CXX_STANDARD_REQUIRED YES
  CXX_EXTENSIONS NO
  EXPORT_NAME Framework
  )




#Installed in the component Framework, with its own CMake targets
#(DocCreatorFrameworkTargets, cf the main CMakeLists.txt): a project uses it
#with find_package(DocCreator COMPONENTS Framework), and links to
#DocCreator::Framework.
#B: it was installed in lib and include, the degradation library in
#CMAKE_INSTALL_LIBDIR and CMAKE_INSTALL_INCLUDEDIR (lib64 on some systems),
#and was not exported: nothing told a project where its headers were, nor
#what it needs.
SET(_framework_include ${CMAKE_INSTALL_INCLUDEDIR}/DocCreatorFramework)
INSTALL(FILES ${headers_global} DESTINATION ${_framework_include} COMPONENT Framework)
INSTALL(FILES ${headers_context} DESTINATION ${_framework_include}/context COMPONENT Framework)
INSTALL(FILES ${headers_core} DESTINATION ${_framework_include}/core COMPONENT Framework)
INSTALL(FILES ${headers_iomanager} DESTINATION ${_framework_include}/iomanager COMPONENT Framework)
INSTALL(FILES ${headers_models} DESTINATION ${_framework_include}/models COMPONENT Framework)
INSTALL(FILES ${headers_models_doc} DESTINATION ${_framework_include}/models/doc COMPONENT Framework)
INSTALL(FILES ${headers_mvc} DESTINATION ${_framework_include}/mvc COMPONENT Framework)
INSTALL(FILES ${headers_patterns} DESTINATION ${_framework_include}/patterns COMPONENT Framework)
#B: was ${Utils_headers}, an undefined variable: no header of Utils was installed
INSTALL(FILES ${headers_utils} DESTINATION ${_framework_include}/Utils COMPONENT Framework)

INSTALL(TARGETS DocCreatorFramework
        EXPORT DocCreatorFrameworkTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT Framework
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT Framework
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT Framework
)

