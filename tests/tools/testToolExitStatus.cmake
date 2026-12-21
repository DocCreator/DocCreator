#[[
  Runs a conversion tool (cleanMesh, removeTexCoords, convertBRSOBJ,
  convertOF) on one input, and checks that its exit status says whether it
  wrote its output.

  B: cleanMesh and removeTexCoords ignored the result of the write, and
  only printed an unhandled output format; convertOF, given an output
  filename, did nothing for an input of another extension, and wrote any
  output extension: all exited with 0.

  Variables: TOOL, INPUT, OUTPUT_EXT (an extension the tool writes, for
  INPUT), WORK_DIR, and BAD_INPUT_EXT (optional: an input extension the
  tool must refuse, a copy of INPUT with it is given).
]]

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")

#run(<name> <expected: 0 or FAIL> <output> <input>)
function(run name expected output input)
  execute_process(
    COMMAND "${TOOL}" "${input}" "${output}"
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _out
    ERROR_VARIABLE _out)
  if(expected STREQUAL "0")
    if(NOT _result EQUAL 0)
      message(FATAL_ERROR "${name}: exit status ${_result}:\n${_out}")
    endif()
    if(NOT EXISTS "${output}")
      message(FATAL_ERROR "${name}: exit status 0, and ${output} not written:\n${_out}")
    endif()
    file(SIZE "${output}" _size)
    if(_size EQUAL 0)
      message(FATAL_ERROR "${name}: exit status 0, and ${output} empty:\n${_out}")
    endif()
  else()
    if(_result EQUAL 0)
      message(FATAL_ERROR "${name}: exit status 0, but nothing could be written:\n${_out}")
    endif()
    if(EXISTS "${output}")
      message(FATAL_ERROR "${name}: ${output} written:\n${_out}")
    endif()
  endif()
  message(STATUS "${name}: ok (exit status ${_result})")
endfunction()

run("written" 0 "${WORK_DIR}/out.${OUTPUT_EXT}" "${INPUT}")
string(TOUPPER "${OUTPUT_EXT}" _upper)
run("upper case extension" 0 "${WORK_DIR}/upper.${_upper}" "${INPUT}")
run("in a missing directory" FAIL "${WORK_DIR}/missing/out.${OUTPUT_EXT}" "${INPUT}")
run("unknown output extension" FAIL "${WORK_DIR}/out.xyz" "${INPUT}")
if(BAD_INPUT_EXT)
  configure_file("${INPUT}" "${WORK_DIR}/input.${BAD_INPUT_EXT}" COPYONLY)
  run("unknown input extension" FAIL "${WORK_DIR}/fromBad.${OUTPUT_EXT}" "${WORK_DIR}/input.${BAD_INPUT_EXT}")
endif()
