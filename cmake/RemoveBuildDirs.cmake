# cmake -DDIR=<path> -P RemoveBuildDirs.cmake
# Deletes every "build" folder (the build output of a sample or lesson project) and every
# .DS_Store file under DIR, so the copies in the app bundle hold only the sources.
file(GLOB_RECURSE _entries LIST_DIRECTORIES true "${DIR}/*")
foreach(_e IN LISTS _entries)
  get_filename_component(_name "${_e}" NAME)
  if(IS_DIRECTORY "${_e}" AND _name STREQUAL "build")
    file(REMOVE_RECURSE "${_e}")
  elseif(_name STREQUAL ".DS_Store")
    file(REMOVE "${_e}")
  endif()
endforeach()
