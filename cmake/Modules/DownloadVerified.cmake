# DOWNLOAD_VERIFIED(<url> <destination> <sha256> <description>)
#
# Download <url> to <destination> and check it against <sha256>.
#
# The archives fetched at configure time are extracted and compiled, and the
# OCR language models are read by tesseract. Without a hash, whoever is able
# to intercept the connection, or able to change what the hosting service
# serves, chooses what is built on the machine of every developer.
#
# A file already present is checked as well: it may have been downloaded
# before the hash was pinned, or replaced since. It is downloaded again when
# it does not match.
#
# When a version is changed, the expected hash has to be changed too: run
# "sha256sum <the archive>" (or "cmake -E sha256sum") and put the result
# next to the version.
#
# A download that receives nothing for DOWNLOAD_INACTIVITY_TIMEOUT seconds
# fails. B: there was no timeout: a connection that stalled, without being
# closed, blocked the configuration forever, on "downloading ...".

SET(DOWNLOAD_INACTIVITY_TIMEOUT 60 CACHE STRING
  "Seconds without data after which a download of the configuration fails")

FUNCTION(DOWNLOAD_VERIFIED url destination sha256 description)

  IF(EXISTS ${destination})
    FILE(SHA256 ${destination} actual_sha256)
    IF(actual_sha256 STREQUAL sha256)
      RETURN()
    ENDIF()
    MESSAGE(WARNING "  ${description}: ${destination} does not have its expected SHA256 (${actual_sha256} instead of ${sha256}): downloading it again")
    FILE(REMOVE ${destination})
  ENDIF()

  MESSAGE(STATUS "  downloading ${description}")
  FILE(DOWNLOAD ${url} ${destination}
    EXPECTED_HASH SHA256=${sha256}
    TLS_VERIFY ON
    INACTIVITY_TIMEOUT ${DOWNLOAD_INACTIVITY_TIMEOUT}
    STATUS status
    LOG log)

  LIST(GET status 0 status_code)
  LIST(GET status 1 status_string)
  IF(NOT status_code EQUAL 0)
    # Do not leave a partial file behind: the next configure would find it
    # in place. (A hash mismatch makes FILE(DOWNLOAD) itself stop the
    # configure; the file it leaves is detected by the check above on the
    # next run, and downloaded again.)
    FILE(REMOVE ${destination})
    MESSAGE(FATAL_ERROR "error: downloading ${url} failed: status code=${status_code} string=${status_string}, log=${log}")
  ENDIF()

ENDFUNCTION()


# FETCH_ARCHIVE_VERIFIED(<url> <sha256> <description> <dirname> <out_var>)
#
# Download the archive <url> (cf DOWNLOAD_VERIFIED()), whose top directory is
# <dirname>, extract it in the build tree, and set <out_var> to the
# directory extracted.
#
# B: the archives were extracted in the source tree, which fails when it is
# read-only, and the result was not checked: an extraction that failed, or
# was interrupted, left a partial directory, which the next configuration
# took as complete because it existed. The directory is now complete only
# once a stamp, with the hash of its archive, is written next to it.
FUNCTION(FETCH_ARCHIVE_VERIFIED url sha256 description dirname out_var)
  SET(root "${CMAKE_BINARY_DIR}/thirdparty")
  SET(dir "${root}/${dirname}")
  SET(stamp "${root}/${dirname}.extracted")
  SET(${out_var} "${dir}" PARENT_SCOPE)

  IF(EXISTS "${stamp}" AND IS_DIRECTORY "${dir}")
    FILE(READ "${stamp}" stamped_sha256)
    IF(stamped_sha256 STREQUAL sha256)
      RETURN()
    ENDIF()
  ENDIF()

  FILE(REMOVE "${stamp}")
  FILE(REMOVE_RECURSE "${dir}" "${dir}.tmp")
  GET_FILENAME_COMPONENT(archive_name "${url}" NAME)
  SET(archive "${root}/${dirname}-${archive_name}")
  DOWNLOAD_VERIFIED("${url}" "${archive}" "${sha256}" "${description}")

  FILE(MAKE_DIRECTORY "${dir}.tmp")
  EXECUTE_PROCESS(COMMAND ${CMAKE_COMMAND} -E tar xzf "${archive}"
    WORKING_DIRECTORY "${dir}.tmp"
    RESULT_VARIABLE result)
  IF(NOT result EQUAL 0 OR NOT IS_DIRECTORY "${dir}.tmp/${dirname}")
    FILE(REMOVE_RECURSE "${dir}.tmp")
    MESSAGE(FATAL_ERROR "error: extracting ${archive} failed (${result}), or it has no ${dirname}/ directory")
  ENDIF()
  FILE(RENAME "${dir}.tmp/${dirname}" "${dir}")
  FILE(REMOVE_RECURSE "${dir}.tmp")
  FILE(WRITE "${stamp}" "${sha256}")
  MESSAGE(STATUS "  ${description} extracted in ${dir}")
ENDFUNCTION()


# CONTENT_SHA256(<dir> <out_var>)
#
# Set <out_var> to the SHA256 of the list of the files of <dir> (its .git
# directory excepted), one "<sha256 of the file>  <path>" line each, in the
# byte order of the paths. The same as, in <dir>:
#   find . -type f ! -path './.git/*' | sed 's|^\./||' | LC_ALL=C sort \
#     | while IFS= read -r f; do printf '%s  %s\n' "$(shasum -a 256 "$f" | cut -d' ' -f1)" "$f"; done \
#     | shasum -a 256
FUNCTION(CONTENT_SHA256 dir out_var)
  FILE(GLOB_RECURSE files RELATIVE "${dir}" LIST_DIRECTORIES false "${dir}/*")
  LIST(FILTER files EXCLUDE REGEX "^\\.git/")
  LIST(SORT files)
  SET(manifest "")
  FOREACH(f IN LISTS files)
    FILE(SHA256 "${dir}/${f}" file_sha256)
    STRING(APPEND manifest "${file_sha256}  ${f}\n")
  ENDFOREACH()
  STRING(SHA256 sum "${manifest}")
  SET(${out_var} "${sum}" PARENT_SCOPE)
ENDFUNCTION()


# _ARCHIVE_ENTRIES_SAFE(<archive> <dirname> <out_var>)
#
# Set <out_var> to TRUE if every entry of <archive> is under <dirname>/,
# has no ".." in its path, and is not a link, FALSE otherwise (and say
# which). "cmake -E tar xf" writes an entry "<dirname>/../../x" outside of
# the directory it extracts into, and a link would let the entries after
# it be written where it points.
FUNCTION(_ARCHIVE_ENTRIES_SAFE archive dirname out_var)
  SET(${out_var} FALSE PARENT_SCOPE)
  EXECUTE_PROCESS(COMMAND ${CMAKE_COMMAND} -E tar tf "${archive}"
    RESULT_VARIABLE result_names OUTPUT_VARIABLE names ERROR_QUIET)
  EXECUTE_PROCESS(COMMAND ${CMAKE_COMMAND} -E tar tvf "${archive}"
    RESULT_VARIABLE result_long OUTPUT_VARIABLE long_listing ERROR_QUIET)
  IF(NOT result_names EQUAL 0 OR NOT result_long EQUAL 0)
    MESSAGE(STATUS "  ${archive} cannot be listed")
    RETURN()
  ENDIF()
  #the lines, as lists: a ";" of a name only matters for the checks below
  # as any other character
  STRING(REPLACE ";" "_" names "${names}")
  STRING(REPLACE "\n" ";" names "${names}")
  FOREACH(name IN LISTS names)
    IF(name STREQUAL "")
      CONTINUE()
    ENDIF()
    STRING(FIND "${name}" "${dirname}/" position)
    IF(NOT position EQUAL 0 OR name MATCHES "(^|/)\\.\\.(/|$)")
      MESSAGE(STATUS "  ${archive}: entry outside of ${dirname}/: ${name}")
      RETURN()
    ENDIF()
  ENDFOREACH()
  STRING(REPLACE ";" "_" long_listing "${long_listing}")
  STRING(REPLACE "\n" ";" long_listing "${long_listing}")
  FOREACH(line IN LISTS long_listing)
    IF(line MATCHES "^[lh]")
      MESSAGE(STATUS "  ${archive}: link: ${line}")
      RETURN()
    ENDIF()
  ENDFOREACH()
  SET(${out_var} TRUE PARENT_SCOPE)
ENDFUNCTION()


# FETCH_ARCHIVE_CONTENT_VERIFIED(<url> <content_sha256> <description> <dirname> <out_var>)
#
# Like FETCH_ARCHIVE_VERIFIED(), for an archive that its hosting service
# makes on demand, whose bytes can change while its files do not: the
# files extracted are checked against <content_sha256> (cf CONTENT_SHA256()),
# and not the archive. Nothing extracted is used before it is checked, and
# nothing is extracted outside of <dirname> (cf _ARCHIVE_ENTRIES_SAFE()).
#
# A directory <dirname> already in place, a checkout of the same version
# put there by a packager (cf the flatpak manifest), is checked the same
# way, and used if it matches.
#
# B: GitLab makes the archives of a tag on demand, and does not guarantee
# that their bytes stay the same: a new compression of the same files
# would have made every fresh configuration fail on the hash of the archive.
FUNCTION(FETCH_ARCHIVE_CONTENT_VERIFIED url content_sha256 description dirname out_var)
  SET(root "${CMAKE_BINARY_DIR}/thirdparty")
  SET(dir "${root}/${dirname}")
  SET(stamp "${root}/${dirname}.extracted")
  SET(${out_var} "${dir}" PARENT_SCOPE)

  IF(EXISTS "${stamp}" AND IS_DIRECTORY "${dir}")
    FILE(READ "${stamp}" stamped_sha256)
    IF(stamped_sha256 STREQUAL content_sha256)
      RETURN()
    ENDIF()
  ENDIF()
  FILE(REMOVE "${stamp}")

  IF(IS_DIRECTORY "${dir}")
    CONTENT_SHA256("${dir}" actual_sha256)
    IF(actual_sha256 STREQUAL content_sha256)
      FILE(WRITE "${stamp}" "${content_sha256}")
      MESSAGE(STATUS "  ${description}: ${dir} checked")
      RETURN()
    ENDIF()
    MESSAGE(WARNING "  ${description}: the content of ${dir} does not have its expected SHA256 (${actual_sha256} instead of ${content_sha256}): downloading it again")
  ENDIF()
  FILE(REMOVE_RECURSE "${dir}" "${dir}.tmp")

  GET_FILENAME_COMPONENT(archive_name "${url}" NAME)
  SET(archive "${root}/${dirname}-${archive_name}")
  #an archive already there is used: it is checked once extracted
  IF(NOT EXISTS "${archive}")
    MESSAGE(STATUS "  downloading ${description}")
    FILE(DOWNLOAD ${url} "${archive}"
      TLS_VERIFY ON
      INACTIVITY_TIMEOUT ${DOWNLOAD_INACTIVITY_TIMEOUT}
      STATUS status
      LOG log)
    LIST(GET status 0 status_code)
    LIST(GET status 1 status_string)
    IF(NOT status_code EQUAL 0)
      FILE(REMOVE "${archive}")
      MESSAGE(FATAL_ERROR "error: downloading ${url} failed: status code=${status_code} string=${status_string}, log=${log}")
    ENDIF()
  ENDIF()

  _ARCHIVE_ENTRIES_SAFE("${archive}" "${dirname}" entries_safe)
  IF(NOT entries_safe)
    FILE(REMOVE "${archive}")
    MESSAGE(FATAL_ERROR "error: ${archive} has an entry outside of ${dirname}/, or a link, and is not extracted. It is removed: configure again to download it again.")
  ENDIF()
  FILE(MAKE_DIRECTORY "${dir}.tmp")
  EXECUTE_PROCESS(COMMAND ${CMAKE_COMMAND} -E tar xf "${archive}"
    WORKING_DIRECTORY "${dir}.tmp"
    RESULT_VARIABLE result)
  IF(NOT result EQUAL 0 OR NOT IS_DIRECTORY "${dir}.tmp/${dirname}")
    FILE(REMOVE_RECURSE "${dir}.tmp")
    FILE(REMOVE "${archive}")
    MESSAGE(FATAL_ERROR "error: extracting ${archive} failed (${result}), or it has no ${dirname}/ directory. It is removed: configure again to download it again.")
  ENDIF()
  CONTENT_SHA256("${dir}.tmp/${dirname}" actual_sha256)
  IF(NOT actual_sha256 STREQUAL content_sha256)
    FILE(REMOVE_RECURSE "${dir}.tmp")
    FILE(REMOVE "${archive}")
    MESSAGE(FATAL_ERROR "error: the content of ${url} does not have its expected SHA256 (${actual_sha256} instead of ${content_sha256}). It is removed: configure again to download it again.")
  ENDIF()
  FILE(RENAME "${dir}.tmp/${dirname}" "${dir}")
  FILE(REMOVE_RECURSE "${dir}.tmp")
  FILE(WRITE "${stamp}" "${content_sha256}")
  MESSAGE(STATUS "  ${description} extracted in ${dir}")
ENDFUNCTION()
