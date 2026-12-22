find_package(Qt6 REQUIRED COMPONENTS Widgets Network)
qt_standard_project_setup()

# Everything but main(), shared by the app and the GUI tests.
add_library(c64wizard_app STATIC
  MainWindow.cpp
  MainWindow.hpp
  MainWindowMenus.cpp
  MainWindowProject.cpp
  MainWindowTabs.cpp
  MainWindowBuild.cpp
  MainWindowRun.cpp
  MainWindowDebug.cpp
  MainWindowBreakpoints.cpp
  MainWindowSamples.cpp
  AppSettings.cpp
  AppSettings.hpp
  BundledCopy.cpp
  BundledCopy.hpp
  FileTypes.cpp
  FileTypes.hpp
  NewFile.cpp
  NewFile.hpp
  QtConversions.cpp
  QtConversions.hpp
  ToolPaths.cpp
  ToolPaths.hpp
  UiStyle.cpp
  UiStyle.hpp
  CodeEditor.cpp
  CodeEditor.hpp
  Keybindings.cpp
  Keybindings.hpp
  Preferences.cpp
  Preferences.hpp
  UltimatePage.cpp
  UltimatePage.hpp
  TemplateFolder.cpp
  TemplateFolder.hpp
  DebugSession.cpp
  DebugSession.hpp
  DebugViews.cpp
  RetroDebuggerLink.cpp
  DebugSessionRetro.cpp
  DebugDocks.cpp
  DebugViews.hpp
  RetroDebuggerLink.hpp
  GraphicsWidgets.cpp
  GraphicsWidgets.hpp
  DocumentEditor.cpp
  CellEditor.cpp
  CharScreenEditor.cpp
  BitmapEditor.cpp
  BitmapCanvas.cpp
  BitmapCanvas.hpp
  ImportImageDialog.cpp
  ImportImageDialog.hpp
  MediaEditor.cpp
  PetsciiFont.cpp
  PetsciiFont.hpp
  DirectoryList.cpp
  DirectoryList.hpp
  SectorMap.cpp
  SectorMap.hpp
  TapeView.cpp
  RelEditor.cpp
  EditTools.cpp
  MediaEditor.hpp
  MapEditor.cpp
  GraphicsEditor.cpp
  GraphicsEditor.hpp
  SpriteEditor.cpp
  SpriteLayers.cpp
  SpriteEditor.hpp
  CharsetEditor.cpp
  CharsetEditor.hpp
  Branding.cpp
  Branding.hpp
  ClickWatcher.mm
  ExportPanel.mm
  ExportPanel.hpp
  ClickWatcher.hpp
  SetupWizard.cpp
  SetupWizard.hpp
  ByteOps.cpp
  ByteOps.hpp
  HexView.cpp
  HexView.hpp
  ByteEditor.cpp
  ByteEditor.hpp
  TextSearch.cpp
  TextSearch.hpp
  FindBar.cpp
  FindBar.hpp
  FindInProject.cpp
  FindInProject.hpp
  Tutorials.cpp
  Tutorials.hpp
  SampleLibrary.cpp
  SampleLibrary.hpp
  ThemeManager.cpp
  ThemeManager.hpp
  ThemesPage.cpp
  ThemesPage.hpp
  MainWindowUltimate.cpp
  ProjectWindows.cpp
  ProjectFiles.cpp
  EmptyStateLabel.cpp
  EmptyStateLabel.hpp
  ToolbarIcons.cpp
  ToolbarIcons.hpp
  UltimatePanel.cpp
  UltimatePanel.hpp
  UltimateWatch.cpp
  UltimateWatch.hpp
  UltimateLive.cpp
  UltimateLive.hpp
  HardwareTestsPanel.cpp
  HardwareTestsPanel.hpp
)
# The Ultimate's REST client and its settings (Qt Core + Network, also used by c64w-build).
add_library(c64_ultimate STATIC
  ViceConnection.cpp
  ViceConnection.hpp
  HardwareTestRunner.cpp
  HardwareTestRunner.hpp
  UltimateClient.cpp
  UltimateClient.hpp
  UltimateSettings.cpp
  UltimateSettings.hpp
)
set_target_properties(c64_ultimate PROPERTIES AUTOMOC ON)
target_include_directories(c64_ultimate PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(c64_ultimate PUBLIC c64::core Qt6::Core Qt6::Network "-framework Security" "-framework CoreFoundation")
target_compile_options(c64_ultimate PRIVATE -Wall -Wextra -Wpedantic)
# the splash / About artwork. No ROMs are bundled: they come from the installed VICE.
qt_add_resources(c64wizard_app "c64wizard_resources" PREFIX "/" BASE resources FILES resources/images/wizard.png)
target_include_directories(c64wizard_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(c64wizard_app PUBLIC c64::core c64_ultimate Qt6::Widgets Qt6::Network)
target_compile_options(c64wizard_app PRIVATE -Wall -Wextra -Wpedantic)
# the AppKit code manages its objects with ARC
set_source_files_properties(ClickWatcher.mm ExportPanel.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
target_link_libraries(c64wizard_app PRIVATE "-framework AppKit")
# fallback when the app runs without bundled samples
target_compile_definitions(c64wizard_app PRIVATE C64W_SOURCE_SAMPLES_DIR="${PROJECT_SOURCE_DIR}/samples"
                           C64W_SOURCE_TUTORIALS_DIR="${PROJECT_SOURCE_DIR}/tutorials"
                           C64W_SOURCE_TEMPLATES_DIR="${PROJECT_SOURCE_DIR}/templates"
                           C64W_VERSION="${PROJECT_VERSION}")

# In-app help (Help > C64Wizard Help, F1): the viewer and the Markdown pages in help/.
target_sources(c64wizard_app PRIVATE HelpWindow.cpp HelpWindow.hpp)
file(GLOB C64W_HELP_PAGES RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/help/*.md" "${CMAKE_CURRENT_SOURCE_DIR}/help/*.txt"
     "${CMAKE_CURRENT_SOURCE_DIR}/help/images/*.png")
qt_add_resources(c64wizard_app "c64wizard_help" PREFIX "/" FILES ${C64W_HELP_PAGES})

set(C64W_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/C64Wizard.icns")
set_source_files_properties(${C64W_ICON} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
qt_add_executable(C64Wizard MACOSX_BUNDLE main.cpp ${C64W_ICON})
target_link_libraries(C64Wizard PRIVATE c64wizard_app)
target_compile_options(C64Wizard PRIVATE -Wall -Wextra -Wpedantic)

set_target_properties(C64Wizard PROPERTIES
  OUTPUT_NAME "C64Wizard"
  MACOSX_BUNDLE_GUI_IDENTIFIER "com.matiaslanzi.c64wizard"
  MACOSX_BUNDLE_BUNDLE_NAME "C64Wizard"
  MACOSX_BUNDLE_ICON_FILE "C64Wizard.icns"
  MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
  MACOSX_BUNDLE_COPYRIGHT "C64Wizard: based on C64 Studio (c) 2011-2019 Georg Rottensteiner, MIT License. New features by Matias Lanzi."
)

# Help > Open Sample Project copies these out of the bundle (without build output).
add_custom_command(TARGET C64Wizard POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_BUNDLE_CONTENT_DIR:C64Wizard>/Resources/samples"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/samples"
          "$<TARGET_BUNDLE_CONTENT_DIR:C64Wizard>/Resources/samples"
  COMMAND ${CMAKE_COMMAND} -DDIR="$<TARGET_BUNDLE_CONTENT_DIR:C64Wizard>/Resources/samples"
          -P "${PROJECT_SOURCE_DIR}/cmake/RemoveBuildDirs.cmake"
  COMMENT "Copying samples into the app bundle")

# Help > Assembly Tutorial / BASIC Tutorial copy their lesson projects out of the bundle.
add_custom_command(TARGET C64Wizard POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_BUNDLE_CONTENT_DIR:C64Wizard>/Resources/tutorials"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/tutorials"
          "$<TARGET_BUNDLE_CONTENT_DIR:C64Wizard>/Resources/tutorials"
  COMMAND ${CMAKE_COMMAND} -DDIR="$<TARGET_BUNDLE_CONTENT_DIR:C64Wizard>/Resources/tutorials"
          -P "${PROJECT_SOURCE_DIR}/cmake/RemoveBuildDirs.cmake"
  COMMENT "Copying tutorials into the app bundle")

# New Project / New File templates, for a copy of the app away from this source tree.
add_custom_command(TARGET C64Wizard POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_BUNDLE_CONTENT_DIR:C64Wizard>/Resources/templates"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/templates"
          "$<TARGET_BUNDLE_CONTENT_DIR:C64Wizard>/Resources/templates"
  COMMENT "Copying templates into the app bundle")
