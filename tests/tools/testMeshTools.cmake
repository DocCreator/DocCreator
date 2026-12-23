#[[
  What the mesh tools write: convertBRSOBJ, cleanMesh and removeTexCoords.
  (testToolExitStatus.cmake checks their exit status only.)

  - convertBRSOBJ: a BRS converted to OBJ, to BRS and to OBJ again gives the
    same OBJ; without an output filename, the input's name is used.
  - removeTexCoords: the same vertices and triangles, without texture
    coordinates.
  - cleanMesh: a degenerate triangle, a duplicated vertex and a vertex used
    by no triangle are removed.

  Variables: CONVERT, CLEAN, REMOVE_TEXCOORDS (the programs), INPUT (a BRS
  file with texture coordinates), WORK_DIR.
]]

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")

#run(<program> <arguments>...): fails unless the exit status is 0
function(run program)
  execute_process(
    COMMAND "${program}" ${ARGN}
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _out
    ERROR_VARIABLE _out)
  if(NOT _result EQUAL 0)
    message(FATAL_ERROR "${program} ${ARGN}: exit status ${_result}:\n${_out}")
  endif()
endfunction()

#count(<variable> <file> <line prefix>): number of lines of the OBJ file
#that start with the prefix ("v ", "vt ", "f "...)
function(count variable file prefix)
  file(STRINGS "${file}" _lines REGEX "^${prefix}")
  list(LENGTH _lines _n)
  set(${variable} ${_n} PARENT_SCOPE)
endfunction()

#same(<file> <file>): fails unless the two files have the same content
function(same a b)
  file(READ "${a}" _a)
  file(READ "${b}" _b)
  if(NOT _a STREQUAL _b)
    message(FATAL_ERROR "${a} and ${b} differ")
  endif()
endfunction()


### convertBRSOBJ
run("${CONVERT}" "${INPUT}" "${WORK_DIR}/a.obj")
run("${CONVERT}" "${WORK_DIR}/a.obj" "${WORK_DIR}/b.brs")
run("${CONVERT}" "${WORK_DIR}/b.brs" "${WORK_DIR}/c.obj")
same("${WORK_DIR}/a.obj" "${WORK_DIR}/c.obj")
count(_v "${WORK_DIR}/a.obj" "v ")
count(_vt "${WORK_DIR}/a.obj" "vt ")
count(_f "${WORK_DIR}/a.obj" "f ")
if(_v EQUAL 0 OR _f EQUAL 0 OR NOT _vt EQUAL _v)
  message(FATAL_ERROR "convertBRSOBJ: ${_v} vertices, ${_vt} texture coordinates, ${_f} triangles")
endif()
message(STATUS "convertBRSOBJ: BRS, OBJ, BRS, OBJ: ok (${_v} vertices, ${_f} triangles)")

#without an output filename: next to the input, with the other extension
file(MAKE_DIRECTORY "${WORK_DIR}/default")
configure_file("${INPUT}" "${WORK_DIR}/default/mesh.brs" COPYONLY)
run("${CONVERT}" "${WORK_DIR}/default/mesh.brs")
if(NOT EXISTS "${WORK_DIR}/default/mesh.obj")
  message(FATAL_ERROR "convertBRSOBJ: mesh.obj not written next to mesh.brs")
endif()
same("${WORK_DIR}/a.obj" "${WORK_DIR}/default/mesh.obj")
message(STATUS "convertBRSOBJ: default output filename: ok")


### removeTexCoords
run("${REMOVE_TEXCOORDS}" "${INPUT}" "${WORK_DIR}/noTexCoords.obj")
count(_v2 "${WORK_DIR}/noTexCoords.obj" "v ")
count(_vt2 "${WORK_DIR}/noTexCoords.obj" "vt ")
count(_f2 "${WORK_DIR}/noTexCoords.obj" "f ")
if(NOT _v2 EQUAL _v OR NOT _f2 EQUAL _f OR NOT _vt2 EQUAL 0)
  message(FATAL_ERROR "removeTexCoords: ${_v2} vertices, ${_vt2} texture coordinates, ${_f2} triangles; expected ${_v}, 0, ${_f}")
endif()
message(STATUS "removeTexCoords: ok")


### cleanMesh
#a square of two triangles; the second one uses vertex 5, a copy of vertex
#3; vertex 6 is used by no triangle, and the third triangle is degenerate
file(WRITE "${WORK_DIR}/dirty.obj"
"v 0 0 0
v 1 0 0
v 1 1 0
v 0 1 0
v 1 1 0
v 5 5 5
v 2 0 0
f 1 2 3
f 1 5 4
f 2 7 7
")
run("${CLEAN}" "${WORK_DIR}/dirty.obj" "${WORK_DIR}/clean.obj")
file(READ "${WORK_DIR}/clean.obj" _clean)
set(_expected
"v 0 0 0
v 1 0 0
v 1 1 0
v 0 1 0
f 1 2 3
f 1 3 4
")
if(NOT _clean STREQUAL _expected)
  message(FATAL_ERROR "cleanMesh wrote:\n${_clean}\nexpected:\n${_expected}")
endif()
message(STATUS "cleanMesh: ok")
