# Test executables stay next to their CMake files, in build/tests.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

add_executable(c64core_tests
  test_binaryio.cpp
  test_gif.cpp
  test_project.cpp
  test_media.cpp
  test_tape.cpp
  test_gcr_rel.cpp
  test_sourcetools.cpp
  test_sourcelinks.cpp
  test_theme.cpp
  test_retrodebugger.cpp
  test_machine.cpp
  test_graphics.cpp
  test_toolchain.cpp
  test_vicemonitor.cpp
  test_debuginfo.cpp
  test_disassembler.cpp
  test_pixelops.cpp
  test_screenops.cpp
  test_bitmap.cpp
  test_disk.cpp
  test_debugtools.cpp
  test_vice_integration.cpp
  test_hardwaretest.cpp
  test_templates.cpp
)
target_link_libraries(c64core_tests PRIVATE c64::core GTest::gtest_main)

# Kick Assembler for the formatter's round trip (the tests skip it when it isn't there),
# and its examples as more sources to format.
find_file(C64W_KICKASS_JAR KickAss.jar PATHS "${CMAKE_SOURCE_DIR}/../KickAssembler" NO_DEFAULT_PATH)
if(NOT C64W_KICKASS_JAR)
  set(C64W_KICKASS_JAR "")
endif()
set(C64W_KICKASS_EXAMPLES "${CMAKE_SOURCE_DIR}/../KickAssembler/Examples" CACHE PATH "Kick Assembler's examples (optional)")

# The C64 character ROM for the font tests: VICE's (none is in the repository); the tests
# that need it skip without it.
if(NOT C64W_CHARGEN)
  file(GLOB _vice_chargen "/Applications/vice*/VICE.app/Contents/Resources/share/vice/C64/chargen-901225-01.bin"
       "/Applications/vice*/share/vice/C64/chargen-901225-01.bin" "/opt/homebrew/share/vice/C64/chargen-901225-01.bin"
       "/usr/local/share/vice/C64/chargen-901225-01.bin")
  list(LENGTH _vice_chargen _n)
  if(_n GREATER 0)
    list(GET _vice_chargen 0 _first)
    set(C64W_CHARGEN "${_first}" CACHE FILEPATH "The C64 character ROM for the tests (optional)")
  else()
    set(C64W_CHARGEN "" CACHE FILEPATH "The C64 character ROM for the tests (optional)")
  endif()
endif()

target_compile_definitions(c64core_tests PRIVATE
  C64W_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
  C64W_SAMPLES_DIR="${CMAKE_SOURCE_DIR}/samples"
  C64W_TUTORIALS_DIR="${CMAKE_SOURCE_DIR}/tutorials"
  C64W_KICKASS_JAR="${C64W_KICKASS_JAR}"
  C64W_KICKASS_EXAMPLES="${C64W_KICKASS_EXAMPLES}"
  C64W_CHARGEN="${C64W_CHARGEN}")

include(GoogleTest)
# tests that start VICE run one at a time (several emulators at once make them time out)
gtest_discover_tests(c64core_tests PROPERTIES RESOURCE_LOCK vice)

# The app's debugger session (Qt Core/Network only) against a real VICE; skipped unless
# C64W_VICE_TESTS=1.
if(C64W_BUILD_APP)
  find_package(Qt6 REQUIRED COMPONENTS Core Network)
  add_executable(debugsession_tests
    test_debugsession.cpp
    test_retrodebugger_link.cpp
    ${PROJECT_SOURCE_DIR}/src/app/DebugSession.cpp
    ${PROJECT_SOURCE_DIR}/src/app/DebugSessionRetro.cpp
    ${PROJECT_SOURCE_DIR}/src/app/RetroDebuggerLink.cpp
    ${PROJECT_SOURCE_DIR}/src/app/RetroDebuggerLink.hpp
    ${PROJECT_SOURCE_DIR}/src/app/ViceConnection.cpp
    ${PROJECT_SOURCE_DIR}/src/app/DebugSession.hpp
    ${PROJECT_SOURCE_DIR}/src/app/ViceConnection.hpp
  )
  set_target_properties(debugsession_tests PROPERTIES AUTOMOC ON)
  target_include_directories(debugsession_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/app)
  target_link_libraries(debugsession_tests PRIVATE c64::core Qt6::Core Qt6::Network GTest::gtest)
  target_compile_definitions(debugsession_tests PRIVATE C64W_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
  target_compile_options(debugsession_tests PRIVATE -Wall -Wextra -Wpedantic)
  # gtest_main is not used: the test owns the QCoreApplication
  target_sources(debugsession_tests PRIVATE debugsession_main.cpp)
  gtest_discover_tests(debugsession_tests PROPERTIES RESOURCE_LOCK vice)
endif()

# GUI tests: real clicks and keys on the MainWindow, offscreen. The VICE part runs only
# with C64W_VICE_TESTS=1.
if(C64W_BUILD_APP)
  find_package(Qt6 REQUIRED COMPONENTS Test)
  add_executable(c64wizard_gui_tests gui/test_gui.cpp)
  set_target_properties(c64wizard_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_gui_tests COMMAND c64wizard_gui_tests)
  set_tests_properties(c64wizard_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180 RESOURCE_LOCK vice)

  add_executable(c64wizard_debug_gui_tests gui/test_debug_gui.cpp)
  set_target_properties(c64wizard_debug_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_debug_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_debug_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_debug_gui_tests COMMAND c64wizard_debug_gui_tests)
  set_tests_properties(c64wizard_debug_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 240 RESOURCE_LOCK vice)

  add_executable(c64wizard_machines_gui_tests gui/test_machines_gui.cpp)
  set_target_properties(c64wizard_machines_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_machines_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_machines_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_machines_gui_tests COMMAND c64wizard_machines_gui_tests)
  set_tests_properties(c64wizard_machines_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTEST_FUNCTION_TIMEOUT=1500000" TIMEOUT 1500 RESOURCE_LOCK vice)

  add_executable(c64wizard_windows_gui_tests gui/test_windows_gui.cpp)
  set_target_properties(c64wizard_windows_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_windows_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_windows_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_windows_gui_tests COMMAND c64wizard_windows_gui_tests)
  set_tests_properties(c64wizard_windows_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)

  add_executable(c64wizard_templates_gui_tests gui/test_templates_gui.cpp)
  set_target_properties(c64wizard_templates_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_templates_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_templates_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_templates_gui_tests COMMAND c64wizard_templates_gui_tests)
  set_tests_properties(c64wizard_templates_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)

  add_executable(c64wizard_keybindings_gui_tests gui/test_keybindings_gui.cpp)
  set_target_properties(c64wizard_keybindings_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_keybindings_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_keybindings_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_keybindings_gui_tests COMMAND c64wizard_keybindings_gui_tests)
  set_tests_properties(c64wizard_keybindings_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)

  add_executable(c64wizard_byteops_tests gui/test_byteops.cpp)
  set_target_properties(c64wizard_byteops_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_byteops_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_byteops_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_byteops_tests COMMAND c64wizard_byteops_tests)
  set_tests_properties(c64wizard_byteops_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)

  add_executable(c64wizard_hexedit_gui_tests gui/test_hexedit_gui.cpp)
  set_target_properties(c64wizard_hexedit_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_hexedit_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_hexedit_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_hexedit_gui_tests COMMAND c64wizard_hexedit_gui_tests)
  set_tests_properties(c64wizard_hexedit_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)

  add_executable(c64wizard_search_tests gui/test_search.cpp)
  set_target_properties(c64wizard_search_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_search_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_search_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_search_tests COMMAND c64wizard_search_tests)
  set_tests_properties(c64wizard_search_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)

  add_executable(c64wizard_edittools_gui_tests gui/test_edittools_gui.cpp)
  set_target_properties(c64wizard_edittools_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_edittools_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_edittools_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_edittools_gui_tests COMMAND c64wizard_edittools_gui_tests)
  set_tests_properties(c64wizard_edittools_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)

  add_executable(c64wizard_find_gui_tests gui/test_find_gui.cpp)
  set_target_properties(c64wizard_find_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_find_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_find_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_find_gui_tests COMMAND c64wizard_find_gui_tests)
  set_tests_properties(c64wizard_find_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)

  add_executable(c64wizard_theme_gui_tests gui/test_theme_gui.cpp)
  set_target_properties(c64wizard_theme_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_theme_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_theme_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_theme_gui_tests COMMAND c64wizard_theme_gui_tests)
  set_tests_properties(c64wizard_theme_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)

  add_executable(c64wizard_minimap_gui_tests gui/test_minimap_gui.cpp)
  set_target_properties(c64wizard_minimap_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_minimap_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_minimap_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_minimap_gui_tests COMMAND c64wizard_minimap_gui_tests)
  set_tests_properties(c64wizard_minimap_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)

  add_executable(c64wizard_tutorials_gui_tests gui/test_tutorials_gui.cpp)
  set_target_properties(c64wizard_tutorials_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_tutorials_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_tutorials_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_definitions(c64wizard_tutorials_gui_tests PRIVATE
                             C64W_SOURCE_TUTORIALS_DIR="${PROJECT_SOURCE_DIR}/tutorials")
  add_test(NAME c64wizard_tutorials_gui_tests COMMAND c64wizard_tutorials_gui_tests)
  set_tests_properties(c64wizard_tutorials_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 300)

  add_executable(c64wizard_setup_gui_tests gui/test_setup_gui.cpp)
  set_target_properties(c64wizard_setup_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_setup_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_setup_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_definitions(c64wizard_setup_gui_tests PRIVATE C64W_SAMPLES_DIR="${CMAKE_SOURCE_DIR}/samples")
  add_test(NAME c64wizard_setup_gui_tests COMMAND c64wizard_setup_gui_tests)
  set_tests_properties(c64wizard_setup_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)

  add_executable(c64wizard_graphics_gui_tests gui/test_graphics_gui.cpp)
  set_target_properties(c64wizard_graphics_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_graphics_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_graphics_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_graphics_gui_tests COMMAND c64wizard_graphics_gui_tests)
  set_tests_properties(c64wizard_graphics_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)

  add_executable(c64wizard_bitmap_gui_tests gui/test_bitmap_gui.cpp)
  set_target_properties(c64wizard_bitmap_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_bitmap_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_bitmap_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_bitmap_gui_tests COMMAND c64wizard_bitmap_gui_tests)
  set_tests_properties(c64wizard_bitmap_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 300)

  add_executable(c64wizard_media_gui_tests gui/test_media_gui.cpp)
  set_target_properties(c64wizard_media_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_media_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_media_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_media_gui_tests COMMAND c64wizard_media_gui_tests)
  set_tests_properties(c64wizard_media_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 400 RESOURCE_LOCK vice)

  add_executable(c64wizard_tape_gui_tests gui/test_tape_gui.cpp)
  set_target_properties(c64wizard_tape_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_tape_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_tape_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_tape_gui_tests COMMAND c64wizard_tape_gui_tests)
  set_tests_properties(c64wizard_tape_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 400 RESOURCE_LOCK vice)

  add_executable(c64wizard_g64_rel_gui_tests gui/test_g64_rel_gui.cpp)
  set_target_properties(c64wizard_g64_rel_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_g64_rel_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_g64_rel_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_g64_rel_gui_tests COMMAND c64wizard_g64_rel_gui_tests)
  set_tests_properties(c64wizard_g64_rel_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 400)

  add_executable(c64wizard_screen_gui_tests gui/test_screen_gui.cpp)
  set_target_properties(c64wizard_screen_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_screen_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_screen_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_screen_gui_tests COMMAND c64wizard_screen_gui_tests)
  set_tests_properties(c64wizard_screen_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 240)
endif()

# The in-app help: bundled pages, links, search, the help window and F1 context help.
if(C64W_BUILD_APP)
  add_executable(c64wizard_help_gui_tests gui/test_help_gui.cpp)
  set_target_properties(c64wizard_help_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_help_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_help_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_help_gui_tests COMMAND c64wizard_help_gui_tests)
  set_tests_properties(c64wizard_help_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)
endif()

# The Ultimate's REST client against a fake Ultimate (HTTP on localhost).
if(C64W_BUILD_APP)
  add_executable(c64wizard_ultimate_tests gui/test_ultimate.cpp gui/FakeUltimate.hpp)
  set_target_properties(c64wizard_ultimate_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_ultimate_tests PRIVATE c64_ultimate Qt6::Test)
  target_compile_options(c64wizard_ultimate_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_ultimate_tests COMMAND c64wizard_ultimate_tests)
  set_tests_properties(c64wizard_ultimate_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)
endif()
if(C64W_BUILD_APP)
  add_executable(c64wizard_ultimate_gui_tests gui/test_ultimate_gui.cpp gui/FakeUltimate.hpp)
  set_target_properties(c64wizard_ultimate_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(c64wizard_ultimate_gui_tests PRIVATE c64wizard_app Qt6::Test)
  target_compile_options(c64wizard_ultimate_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME c64wizard_ultimate_gui_tests COMMAND c64wizard_ultimate_gui_tests)
  target_compile_definitions(c64wizard_ultimate_gui_tests PRIVATE C64W_CLI="$<TARGET_FILE:c64w-build>")
  add_dependencies(c64wizard_ultimate_gui_tests c64w-build)
  set_tests_properties(c64wizard_ultimate_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 600 RESOURCE_LOCK vice)
endif()
