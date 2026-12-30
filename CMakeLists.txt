cmake_minimum_required(VERSION 3.21)
project(NkPhotos VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 QuickDialogs2 Concurrent DBus Sql Multimedia LinguistTools)
find_package(KF6WindowSystem 6.0 REQUIRED)
qt_standard_project_setup(REQUIRES 6.8)
include(GNUInstallDirs)
add_subdirectory(third_party/nextkdeAppDemo/shared/qml kos-ui)
qt_add_library(photos_core STATIC
    src/LanguageSettings.cpp src/LanguageSettings.h
    src/PhotoLibrary.cpp src/PhotoLibrary.h
    src/ImageProvider.cpp src/ImageProvider.h
    src/EditorBridge.cpp src/EditorBridge.h
    src/LibraryStore.cpp src/LibraryStore.h
    src/ShareBridge.cpp src/ShareBridge.h)
target_link_libraries(photos_core PUBLIC Qt6::Core Qt6::Gui Qt6::Quick Qt6::Concurrent Qt6::DBus Qt6::Sql Qt6::Multimedia KF6::WindowSystem)
target_include_directories(photos_core PUBLIC src)
qt_add_executable(nkphotos src/main.cpp src/Instance.h src/ScreenshotCapture.cpp src/ScreenshotCapture.h)
qt_add_library(photos_ui STATIC)
qt_add_qml_module(photos_ui URI Nk.Photos VERSION 1.0 RESOURCE_PREFIX /qt/qml
    QML_FILES qml/Main.qml qml/PhotoViewer.qml qml/ZoomArea.qml
        qml/PhotoAction.qml qml/LibraryRow.qml qml/GalleryView.qml
        qml/VideoViewer.qml qml/SlideshowControls.qml
        qml/LibrarySidebar.qml qml/DateBrowser.qml qml/CollectionBrowser.qml
        qml/LibraryDialog.qml qml/LibraryDialogs.qml qml/MemoryEditor.qml
        qml/MediaInfoPanel.qml qml/LibraryActionMenu.qml)
include("${CMAKE_CURRENT_SOURCE_DIR}/third_party/nextkdeAppDemo/shared/platform/sidebar/KosSidebarBlur.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/third_party/nextkdeAppDemo/shared/platform/windowcontrols/KosWindowControlsHost.cmake")
kos_add_sidebar_blur(photos_ui)
kos_add_window_controls(photos_ui)
target_link_libraries(photos_ui PUBLIC Kos::Ui Kos::UiPlugin Qt6::QuickControls2 Qt6::QuickDialogs2)
target_link_libraries(nkphotos PRIVATE photos_core photos_ui photos_uiplugin)
qt_add_translations(nkphotos
    SOURCE_TARGETS nkphotos photos_core photos_ui
    SOURCES third_party/nextkdeAppDemo/shared/qml/foundation/KosWindowControls.qml
    TS_FILES translations/nkphotos_zh_CN.ts
    PLURALS_TS_FILE translations/nkphotos_en.ts
    LUPDATE_OPTIONS -no-obsolete -locations none
    LRELEASE_TARGET photos_translations RESOURCE_PREFIX /i18n)
install(TARGETS nkphotos RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/org.nextks.photos.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/org.nextks.photos.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES data/org.nextks.photos.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES LICENSE NOTICE.md DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/nkphotos)
install(DIRECTORY LICENSES/ DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/nkphotos)
option(NKPHOTOS_BUILD_TESTS "Build isolated synthetic regression tests" OFF)
if(NKPHOTOS_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(photos_tests tests/PhotoTests.cpp)
    target_link_libraries(photos_tests PRIVATE photos_core Qt6::Test)
    add_dependencies(photos_tests photos_translations)
    add_test(NAME photos COMMAND photos_tests)
    set_tests_properties(photos PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(photos_ui_tests tests/UiTests.cpp)
    target_link_libraries(photos_ui_tests PRIVATE photos_core photos_ui photos_uiplugin Qt6::Test)
    add_dependencies(photos_ui_tests photos_translations)
    add_test(NAME photos_ui COMMAND photos_ui_tests)
    set_tests_properties(photos_ui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
    find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)
    qt_add_executable(photos_desktop_tests tests/DesktopTests.cpp)
    target_link_libraries(photos_desktop_tests PRIVATE photos_core Qt6::Test)
    add_test(NAME photos_desktop COMMAND ${DBUS_RUN_SESSION} --config-file=${CMAKE_CURRENT_SOURCE_DIR}/tests/session-bus.conf -- $<TARGET_FILE:photos_desktop_tests>)
    set_tests_properties(photos_desktop PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;NKPHOTOS_PRIVATE_TEST_BUS=1" TIMEOUT 40)
endif()
