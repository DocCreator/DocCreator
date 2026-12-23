# A project outside the DocCreator tree, that uses the installed degradation
# library through its CMake package only. testInstalledPackage installs the
# library, then configures, builds and runs this project against it (cf.
# tests/CMakeLists.txt and RunPackageTest.cmake).

cmake_minimum_required(VERSION 3.16)
project(DocCreatorPackageConsumer CXX)

option(WITH_FRAMEWORK "use the framework too (component Framework)" OFF)

if(WITH_FRAMEWORK)
  find_package(DocCreator 1.2 REQUIRED COMPONENTS Degradations Framework)
else()
  find_package(DocCreator 1.2 REQUIRED COMPONENTS Degradations)
endif()

add_executable(consumer consumer.cpp)
target_link_libraries(consumer PRIVATE DocCreator::Degradations)

if(WITH_FRAMEWORK)
  add_executable(consumer_framework consumer_framework.cpp)
  target_link_libraries(consumer_framework PRIVATE DocCreator::Framework)
endif()
