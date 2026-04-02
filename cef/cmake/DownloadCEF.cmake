# Download and extract CEF binary distribution at configure time.
# Based on https://github.com/chromiumembedded/cef-project/blob/master/cmake/DownloadCEF.cmake

function(DownloadCEF platform version download_dir)
  set(CEF_DISTRIBUTION "cef_binary_${version}_${platform}_minimal")
  set(CEF_DOWNLOAD_DIR "${download_dir}")
  set(CEF_ROOT "${CEF_DOWNLOAD_DIR}/${CEF_DISTRIBUTION}" CACHE INTERNAL "CEF_ROOT")

  if(NOT IS_DIRECTORY "${CEF_ROOT}")
    set(CEF_DOWNLOAD_FILENAME "${CEF_DISTRIBUTION}.tar.bz2")
    set(CEF_DOWNLOAD_PATH "${CEF_DOWNLOAD_DIR}/${CEF_DOWNLOAD_FILENAME}")
    if(NOT EXISTS "${CEF_DOWNLOAD_PATH}")
      set(CEF_DOWNLOAD_URL "https://cef-builds.spotifycdn.com/${CEF_DOWNLOAD_FILENAME}")
      string(REPLACE "+" "%2B" CEF_DOWNLOAD_URL_ESCAPED "${CEF_DOWNLOAD_URL}")

      message(STATUS "Downloading CEF: ${CEF_DOWNLOAD_URL_ESCAPED}")
      file(DOWNLOAD
        "${CEF_DOWNLOAD_URL_ESCAPED}"
        "${CEF_DOWNLOAD_PATH}"
        SHOW_PROGRESS
      )
    endif()

    message(STATUS "Extracting CEF: ${CEF_DOWNLOAD_FILENAME}")
    execute_process(
      COMMAND ${CMAKE_COMMAND} -E tar xjf "${CEF_DOWNLOAD_PATH}"
      WORKING_DIRECTORY "${CEF_DOWNLOAD_DIR}"
      RESULT_VARIABLE EXTRACT_RESULT
    )
    if(NOT EXTRACT_RESULT EQUAL 0)
      message(FATAL_ERROR "Failed to extract CEF")
    endif()
  endif()
endfunction()
