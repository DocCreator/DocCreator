#[[
  What convertOF writes: a binary font (.bof) converted to XML (.of) and
  back gives the same file, and the XML of the two is the same; without an
  output filename, the input's name is used, with the other extension.
  (testToolExitStatus.cmake checks its exit status only.)

  Variables: TOOL, INPUT (a .bof font), WORK_DIR.
]]

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")

function(run)
  execute_process(
    COMMAND "${TOOL}" ${ARGN}
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _out
    ERROR_VARIABLE _out)
  if(NOT _result EQUAL 0)
    message(FATAL_ERROR "convertOF ${ARGN}: exit status ${_result}:\n${_out}")
  endif()
endfunction()

function(same a b)
  file(READ "${a}" _a HEX)
  file(READ "${b}" _b HEX)
  if(NOT _a STREQUAL _b)
    message(FATAL_ERROR "${a} and ${b} differ")
  endif()
endfunction()

run("${INPUT}" "${WORK_DIR}/a.of")
run("${WORK_DIR}/a.of" "${WORK_DIR}/b.bof")
run("${WORK_DIR}/b.bof" "${WORK_DIR}/c.of")
same("${WORK_DIR}/a.of" "${WORK_DIR}/c.of")
same("${INPUT}" "${WORK_DIR}/b.bof")
file(STRINGS "${WORK_DIR}/a.of" _letters REGEX "<letter")
list(LENGTH _letters _n)
if(_n EQUAL 0)
  message(FATAL_ERROR "convertOF: no letter in ${WORK_DIR}/a.of")
endif()
message(STATUS "convertOF: BOF, OF, BOF, OF: ok (${_n} letters)")

#without an output filename
configure_file("${INPUT}" "${WORK_DIR}/font.bof" COPYONLY)
run("${WORK_DIR}/font.bof")
if(NOT EXISTS "${WORK_DIR}/font.of")
  message(FATAL_ERROR "convertOF: font.of not written next to font.bof")
endif()
same("${WORK_DIR}/a.of" "${WORK_DIR}/font.of")
message(STATUS "convertOF: default output filename: ok")
