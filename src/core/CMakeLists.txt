add_library(c64core STATIC
  src/BinaryIO.cpp
  src/Project.cpp
  src/ProjectFile.cpp
  src/ForeignProject.cpp
  src/Media.cpp
  src/Tape.cpp
  src/Gcr.cpp
  src/Graphics.cpp
  src/Gif.cpp
  src/Toolchain.cpp
  src/ViceMonitor.cpp
  src/DebugInfo.cpp
  src/Disassembler.cpp
  src/PixelOps.cpp
  src/ScreenOps.cpp
  src/DebugTools.cpp
  src/Bitmap.cpp
  src/SourceTools.cpp
  src/SourceLinks.cpp
  src/Theme.cpp
  src/C64Font.cpp
  src/RetroDebugger.cpp
  src/Machine.cpp
  src/HardwareTest.cpp
  src/Templates.cpp
)
add_library(c64::core ALIAS c64core)

# The text files of data/ are compiled in (EmbeddedFiles.hpp).
foreach(folder templates schemes)
  file(GLOB data_files CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/data/${folder}/*")
  set(generated "${CMAKE_CURRENT_BINARY_DIR}/embedded_${folder}.cpp")
  add_custom_command(OUTPUT "${generated}"
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${generated} -DFUNCTION=${folder}
            -DDIR=${CMAKE_CURRENT_SOURCE_DIR}/data/${folder} -P "${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake"
    DEPENDS ${data_files} "${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake"
    COMMENT "Embedding data/${folder}" VERBATIM)
  target_sources(c64core PRIVATE "${generated}")
endforeach()

target_include_directories(c64core PUBLIC include PRIVATE src)
target_link_libraries(c64core PRIVATE nlohmann_json::nlohmann_json)

target_compile_options(c64core PRIVATE -Wall -Wextra -Wpedantic -Wshorten-64-to-32)
