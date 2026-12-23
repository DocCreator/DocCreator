
# The python bindings are tested through pytest, on the module built in
# wrapper/python: it is put on PYTHONPATH below rather than installed.
#
# B: without pytest or numpy, the test was not added, which only a line of
# the configuration said: ctest passed, with the bindings untested. The
# test is now added anyway, and reported by ctest as skipped; with
# PYTHON_TESTS_REQUIRED (CI), the configuration stops instead.
FIND_PACKAGE(Python QUIET COMPONENTS Interpreter)

SET(_python_tests_missing "")
IF(NOT Python_Interpreter_FOUND)
  SET(_python_tests_missing "no python interpreter found")
ELSE()
  EXECUTE_PROCESS(COMMAND ${Python_EXECUTABLE} -c "import pytest, numpy"
    RESULT_VARIABLE _pytest_result
    OUTPUT_QUIET ERROR_QUIET)
  IF(NOT _pytest_result EQUAL 0)
    SET(_python_tests_missing "pytest and numpy are needed for ${Python_EXECUTABLE}")
  ENDIF()
ENDIF()

IF(_python_tests_missing)
  IF(PYTHON_TESTS_REQUIRED)
    MESSAGE(FATAL_ERROR "Python tests: ${_python_tests_missing} (PYTHON_TESTS_REQUIRED is ON)")
  ENDIF()
  MESSAGE(WARNING "Python tests SKIPPED (${_python_tests_missing})")
  ADD_TEST(NAME testDegradationsPython
    COMMAND ${CMAKE_COMMAND} -E echo "SKIPPED: ${_python_tests_missing}")
  SET_TESTS_PROPERTIES(testDegradationsPython PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIPPED:")
  doccreator_test_properties(testDegradationsPython python)
  RETURN()
ENDIF()

#B: pytest wrote its cache (.pytest_cache), and python the bytecode of the
# tests (__pycache__), next to them, in the source tree: neither is written
ADD_TEST(NAME testDegradationsPython
  COMMAND ${Python_EXECUTABLE} -m pytest -q --no-header -p no:cacheprovider
          ${CMAKE_CURRENT_SOURCE_DIR}/test_degradations.py)

#the module is named DocCreatorPy.cpython-*.so and sits next to its target
SET_TESTS_PROPERTIES(testDegradationsPython PROPERTIES
  ENVIRONMENT "PYTHONPATH=$<TARGET_FILE_DIR:DocCreatorPy>;PYTHONDONTWRITEBYTECODE=1"
  )
doccreator_test_properties(testDegradationsPython python)

MESSAGE(STATUS "Python tests ENABLED")
