#[[
  Runs DocCreatorDegradator on one image, with its data found in several ways.

  B: the program only used the data of the source tree, compiled in: the
  installed program, run on another machine, silently made no phantom
  characters, stains, holes nor 3D distortion.

  Variables: DEGRADATOR, WORK_DIR, SOURCE_DATA_DIR, COPY_PROGRAM (whether the
  program can be run from a copy, to check the data installed with it: not
  on Windows, where it would not find its DLLs).
]]

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}/input" "${WORK_DIR}/output")
#one small image, from the data
file(GLOB _images "${SOURCE_DATA_DIR}/Image/phantomPatterns/*.png")
list(GET _images 0 _image)
file(COPY "${_image}" DESTINATION "${WORK_DIR}/input")

#a data directory without anything
file(MAKE_DIRECTORY "${WORK_DIR}/emptyData/Image")
#a data directory with the phantom patterns only
file(MAKE_DIRECTORY "${WORK_DIR}/phantomData/Image")
file(COPY "${SOURCE_DATA_DIR}/Image/phantomPatterns" DESTINATION "${WORK_DIR}/phantomData/Image")

#run(<name> <expected regexes>... [NOT <unexpected regexes>...]), with the
#environment and the arguments of _env and _args
function(run name)
  execute_process(
    COMMAND ${CMAKE_COMMAND} -E env ${_env} ${_program} ${_args}
            "${WORK_DIR}/input" "${WORK_DIR}/output"
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _out
    ERROR_VARIABLE _out)
  if(NOT _result EQUAL 0)
    message(FATAL_ERROR "${name}: exit status ${_result}:\n${_out}")
  endif()
  set(_expected TRUE)
  foreach(_re IN LISTS ARGN)
    if(_re STREQUAL "NOT")
      set(_expected FALSE)
    elseif(_expected AND NOT _out MATCHES "${_re}")
      message(FATAL_ERROR "${name}: \"${_re}\" not found in:\n${_out}")
    elseif(NOT _expected AND _out MATCHES "${_re}")
      message(FATAL_ERROR "${name}: \"${_re}\" found in:\n${_out}")
    endif()
  endforeach()
  message(STATUS "${name}: ok")
endfunction()

set(_program "${DEGRADATOR}")

#given with --data: what is missing is said
set(_env "DOCCREATOR_DATA_DIR=")
set(_args --data "${WORK_DIR}/emptyData")
run("--data, empty" "data directory: [^\n]*emptyData"
    "phantom characters disabled" "stains disabled" "holes disabled")

set(_args --data "${WORK_DIR}/phantomData")
run("--data, phantom patterns" "data directory: [^\n]*phantomData"
    "stains disabled" NOT "phantom characters disabled")

#from the environment
set(_env "DOCCREATOR_DATA_DIR=${WORK_DIR}/phantomData")
set(_args "")
run("DOCCREATOR_DATA_DIR" "data directory: [^\n]*phantomData"
    NOT "phantom characters disabled")

#--data comes first
set(_args --data "${WORK_DIR}/emptyData")
run("--data before DOCCREATOR_DATA_DIR" "data directory: [^\n]*emptyData")

#installed: <prefix>/bin/program and <prefix>/share/DocCreator/data
if(COPY_PROGRAM)
  file(MAKE_DIRECTORY "${WORK_DIR}/prefix/bin" "${WORK_DIR}/prefix/share/DocCreator")
  file(COPY "${DEGRADATOR}" DESTINATION "${WORK_DIR}/prefix/bin")
  file(COPY "${WORK_DIR}/phantomData/" DESTINATION "${WORK_DIR}/prefix/share/DocCreator/data")
  get_filename_component(_name "${DEGRADATOR}" NAME)
  set(_program "${WORK_DIR}/prefix/bin/${_name}")
  set(_env "DOCCREATOR_DATA_DIR=")
  set(_args "")
  run("installed" "data directory: [^\n]*prefix/share/DocCreator/data"
      NOT "phantom characters disabled")
endif()
