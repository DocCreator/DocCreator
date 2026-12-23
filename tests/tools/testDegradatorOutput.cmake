#[[
  What DocCreatorDegradator writes: for each image of the input directory,
  one image of the same size in the output directory, named after it with
  the degradations applied, all of them in turn (cf. the do_* constants of
  tools/degradator.cpp). The 3D distortion is applied only when the
  program can render it (_td).
  (testDegradatorData.cmake checks how the program finds its data.)

  Variables: DEGRADATOR, WORK_DIR, SOURCE_DATA_DIR.
]]

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}/input" "${WORK_DIR}/output")
#a page, and a small image (also the verso of the bleed-through)
configure_file("${SOURCE_DATA_DIR}/Image/Bmt_res2812_002.png" "${WORK_DIR}/input/page.png" COPYONLY)
configure_file("${SOURCE_DATA_DIR}/Image/phantomPatterns/pattern1.png" "${WORK_DIR}/input/small.png" COPYONLY)

execute_process(
  COMMAND ${CMAKE_COMMAND} -E env DOCCREATOR_DATA_DIR=
          "${DEGRADATOR}" --data "${SOURCE_DATA_DIR}"
          "${WORK_DIR}/input" "${WORK_DIR}/output"
  RESULT_VARIABLE _result
  OUTPUT_VARIABLE _out
  ERROR_VARIABLE _out)
if(NOT _result EQUAL 0)
  message(FATAL_ERROR "exit status ${_result}:\n${_out}")
endif()

#pngSize(<variable> <file>): "<width>x<height>", from the IHDR chunk
function(pngSize variable file)
  file(READ "${file}" _header LIMIT 24 HEX)
  string(SUBSTRING "${_header}" 32 8 _w)
  string(SUBSTRING "${_header}" 40 8 _h)
  math(EXPR _w "0x${_w}")
  math(EXPR _h "0x${_h}")
  set(${variable} "${_w}x${_h}" PARENT_SCOPE)
endfunction()

file(GLOB _outputs RELATIVE "${WORK_DIR}/output" "${WORK_DIR}/output/*")
list(LENGTH _outputs _n)
if(NOT _n EQUAL 2)
  message(FATAL_ERROR "${_n} images written, expected 2: ${_outputs}\n${_out}")
endif()
foreach(_name page small)
  set(_found "")
  foreach(_output IN LISTS _outputs)
    if(_output MATCHES "^${_name}_bt_cd_ph_gdd_nd_bl_rt_sh_ho_ed(_td)?\\.png$")
      set(_found "${_output}")
    endif()
  endforeach()
  if(NOT _found)
    message(FATAL_ERROR "no degraded image of ${_name}.png in: ${_outputs}\n${_out}")
  endif()
  pngSize(_in "${WORK_DIR}/input/${_name}.png")
  pngSize(_res "${WORK_DIR}/output/${_found}")
  if(NOT _in STREQUAL _res)
    message(FATAL_ERROR "${_found}: ${_res}, the input is ${_in}")
  endif()
  message(STATUS "${_found}: ok (${_res})")
endforeach()
