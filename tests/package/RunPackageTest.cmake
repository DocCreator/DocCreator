# Run by testInstalledPackage (cf. tests/CMakeLists.txt), as "cmake -P",
# with: BINARY_DIR CONSUMER_SOURCE_DIR WORK_DIR CXX_COMPILER CXX_FLAGS
# BUILD_TYPE OPENCV_DIR CONFIG GENERATOR GENERATOR_PLATFORM MAKE_PROGRAM, and
# QT_DIR (the directory of Qt<major>Config.cmake) when the framework is built
#
# 1. installs the component Degradations of the build in BINARY_DIR into
#    WORK_DIR/prefix: the library, its headers and its CMake package; and the
#    component Framework when QT_DIR is given (the framework is built);
# 2. configures and builds the project of CONSUMER_SOURCE_DIR against that
#    prefix, with find_package() only;
# 3. runs the programs it builds.

foreach(var BINARY_DIR CONSUMER_SOURCE_DIR WORK_DIR CXX_COMPILER)
  if(NOT DEFINED ${var})
    message(FATAL_ERROR "RunPackageTest.cmake: ${var} is not set")
  endif()
endforeach()

set(prefix "${WORK_DIR}/prefix")
set(build "${WORK_DIR}/build")
file(REMOVE_RECURSE "${WORK_DIR}")

function(run what)
  execute_process(COMMAND ${ARGN} RESULT_VARIABLE result)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "testInstalledPackage: ${what} failed")
  endif()
endfunction()

set(configArgs)
if(CONFIG)
  set(configArgs --config "${CONFIG}")
endif()

#the consumer is built with the generator and the build tool of this
#build: CMake's default generator may have no build tool on the machine,
#as make on a machine that builds with Ninja
set(generatorArgs)
if(GENERATOR)
  list(APPEND generatorArgs -G "${GENERATOR}")
endif()
if(GENERATOR_PLATFORM)
  list(APPEND generatorArgs -A "${GENERATOR_PLATFORM}")
endif()
if(MAKE_PROGRAM)
  list(APPEND generatorArgs "-DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}")
endif()

run("installing the component Degradations"
  "${CMAKE_COMMAND}" --install "${BINARY_DIR}" --prefix "${prefix}"
  --component Degradations ${configArgs})
set(frameworkArgs)
if(QT_DIR)
  run("installing the component Framework"
    "${CMAKE_COMMAND}" --install "${BINARY_DIR}" --prefix "${prefix}"
    --component Framework ${configArgs})
  #QT_DIR is the directory of Qt<major>Config.cmake
  get_filename_component(qtPackage "${QT_DIR}" NAME)
  set(frameworkArgs -DWITH_FRAMEWORK=ON "-D${qtPackage}_DIR=${QT_DIR}")
endif()

run("configuring the consumer project"
  "${CMAKE_COMMAND}" -S "${CONSUMER_SOURCE_DIR}" -B "${build}"
  ${generatorArgs}
  "-DCMAKE_PREFIX_PATH=${prefix}"
  "-DOpenCV_DIR=${OPENCV_DIR}"
  "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}"
  "-DCMAKE_CXX_FLAGS=${CXX_FLAGS}"
  "-DCMAKE_BUILD_TYPE=${BUILD_TYPE}"
  ${frameworkArgs})

run("building the consumer project"
  "${CMAKE_COMMAND}" --build "${build}" ${configArgs})

#in the build directory with one configuration, in the directory of the
#configuration with several (Visual Studio, Xcode)
set(programs consumer)
if(QT_DIR)
  list(APPEND programs consumer_framework)
endif()
foreach(name IN LISTS programs)
  set(program "")
  foreach(candidate "${build}/${name}" "${build}/${name}.exe"
                    "${build}/${CONFIG}/${name}" "${build}/${CONFIG}/${name}.exe")
    if(NOT program AND EXISTS "${candidate}" AND NOT IS_DIRECTORY "${candidate}")
      set(program "${candidate}")
    endif()
  endforeach()
  if(NOT program)
    message(FATAL_ERROR "testInstalledPackage: the program ${name} was not found in ${build}")
  endif()
  run("running the program ${name}" "${program}")
endforeach()
