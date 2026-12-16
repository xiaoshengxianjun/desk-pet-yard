cmake_minimum_required(VERSION 3.22)
project(DeskPetYard VERSION 0.1.4 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick Widgets Sql Network)
# Qt 6.8 adds a legacy AGL link even when the selected macOS SDK has removed it.
if(APPLE AND TARGET WrapOpenGL::WrapOpenGL)
    set(pet_sdk "${CMAKE_OSX_SYSROOT}")
    if(NOT IS_ABSOLUTE "${pet_sdk}")
        execute_process(COMMAND xcrun --sdk macosx --show-sdk-path OUTPUT_VARIABLE pet_sdk
                        OUTPUT_STRIP_TRAILING_WHITESPACE)
    endif()
    if(NOT EXISTS "${pet_sdk}/System/Library/Frameworks/AGL.framework")
        get_target_property(qt_gl_links WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
        list(FILTER qt_gl_links EXCLUDE REGEX "AGL(\\.framework)?$")
        set_property(TARGET WrapOpenGL::WrapOpenGL PROPERTY INTERFACE_LINK_LIBRARIES "${qt_gl_links}")
    endif()
endif()
qt_standard_project_setup(REQUIRES 6.8)
add_library(yard_core OBJECT
    src/application.cpp src/application.h src/adoption.cpp src/adoption.h
    src/home.cpp src/home.h src/reminders.cpp src/reminders.h src/neighborhood.cpp src/neighborhood.h
    src/frenzyroute.cpp src/frenzyroute.h
    src/petmenu.cpp src/petmenu.h
    src/petwindow.cpp src/petwindow.h src/pettype.cpp src/pettype.h src/store.cpp src/store.h src/yard.cpp src/yard.h src/visit.cpp src/visit.h)
target_include_directories(yard_core PUBLIC src)
qt_add_executable(DeskPetYard WIN32 MACOSX_BUNDLE src/main.cpp)
target_link_libraries(DeskPetYard PRIVATE yard_core)
if(MINGW AND CMAKE_CROSSCOMPILING)
    # Use the cross toolchain's GUI startup and main() instead of Qt's MSVCRT-specific entry point.
    set_target_properties(DeskPetYard PROPERTIES qt_no_entrypoint TRUE)
endif()
qt_add_qml_module(DeskPetYard URI DeskPet RESOURCE_PREFIX /qt/qml
    VERSION 1.0 NO_CACHEGEN QML_FILES qml/Pet.qml)
qt_add_resources(yard_core pony_assets PREFIX "/"
    FILES assets/rabbit/cream.png assets/rabbit/cream-portrait.png
          assets/pig/rose.png assets/pig/rose-portrait.png
          assets/mouse/pearl.png assets/mouse/pearl-portrait.png
          assets/rooster/copper.png assets/rooster/copper-portrait.png
          assets/dragon/jade.png assets/dragon/jade-portrait.png
          assets/snake/corn.png assets/snake/corn-portrait.png
          assets/dog/village.png assets/dog/village-portrait.png
          assets/cat/tabby.png assets/cat/tabby-portrait.png
          assets/pony/chestnut.png assets/calf/piebald.png assets/animations.json assets/pony/icon.png
          assets/pony/chestnut-portrait.png assets/calf/piebald-portrait.png
          assets/ui/chevron-down.png assets/ui/chevron-left.png assets/ui/chevron-right.png)
target_compile_definitions(yard_core PRIVATE DESKPET_VERSION="${PROJECT_VERSION}")
target_link_libraries(yard_core PUBLIC Qt6::Quick Qt6::Widgets Qt6::Sql Qt6::Network)
if(MSVC)
    target_compile_options(yard_core PUBLIC /utf-8)
endif()
set_target_properties(DeskPetYard PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info.plist.in"
    MACOSX_BUNDLE_GUI_IDENTIFIER "app.deskpetyard.desktop"
    MACOSX_BUNDLE_BUNDLE_NAME "桌角小宠"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION 7)
if(APPLE)
    enable_language(OBJCXX)
    target_sources(yard_core PRIVATE src/panel_mac.mm)
    target_link_libraries(yard_core PUBLIC "-framework AppKit")
    set_source_files_properties(src/panel_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    set_source_files_properties(assets/pony/pony.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(DeskPetYard PRIVATE assets/pony/pony.icns)
elseif(WIN32)
    enable_language(RC)
    configure_file(packaging/windows/icon.rc.in "${CMAKE_CURRENT_BINARY_DIR}/deskpet.rc" @ONLY)
    target_sources(DeskPetYard PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/deskpet.rc")
    target_sources(yard_core PRIVATE src/session_win.cpp)
    target_link_libraries(yard_core PUBLIC wtsapi32)
endif()
install(TARGETS DeskPetYard BUNDLE DESTINATION . RUNTIME DESTINATION bin)
if(APPLE)
    set(pet_notice_dir DeskPetYard.app/Contents/Resources)
else()
    set(pet_notice_dir bin)
endif()
install(FILES packaging/THIRD-PARTY.md DESTINATION "${pet_notice_dir}")
install(DIRECTORY packaging/licenses DESTINATION "${pet_notice_dir}")
if(NOT CMAKE_CROSSCOMPILING)
    qt_generate_deploy_qml_app_script(TARGET DeskPetYard OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR)
    install(SCRIPT ${deploy_script})
    if(APPLE)
        # macdeployqt can copy optional SQL drivers with unavailable vendor libraries.
        install(CODE [[
            file(GLOB drivers "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/DeskPetYard.app/Contents/PlugIns/sqldrivers/*.dylib")
            list(FILTER drivers EXCLUDE REGEX "/libqsqlite[.]dylib$")
            if(drivers)
                file(REMOVE ${drivers})
            endif()
        ]])
    endif()
endif()
include(CTest)
if(BUILD_TESTING)
    add_executable(DeskPetYardTests tests/runner.cpp tests/management.cpp tests/adoption_smoke.cpp tests/lifecycle.cpp tests/frenzy.cpp tests/frenzy_turns.cpp tests/edge_run.cpp)
    target_link_libraries(DeskPetYardTests PRIVATE yard_core)
    qt_add_resources(DeskPetYardTests test_qml PREFIX "/qt/qml/DeskPet" FILES qml/Pet.qml)
    if(NOT CMAKE_CROSSCOMPILING)
        add_test(NAME prototype-smoke COMMAND DeskPetYardTests --smoke-test)
        foreach(species dog cat dragon snake mouse rooster rabbit pig)
            add_test(NAME loopback-${species} COMMAND DeskPetYardTests --smoke-lan-${species})
        endforeach()
        add_test(NAME loopback-visit COMMAND DeskPetYardTests --smoke-lan)
        add_test(NAME reminder-bubble COMMAND DeskPetYardTests --smoke-bubble)
        set_tests_properties(reminder-bubble PROPERTIES TIMEOUT 75 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        add_test(NAME yard-management COMMAND DeskPetYardTests --smoke-management)
        add_test(NAME automatic-neighborhood COMMAND DeskPetYardTests --smoke-neighborhood)
        add_test(NAME first-adoption COMMAND DeskPetYardTests --smoke-adoption)
        add_test(NAME process-lifecycle COMMAND DeskPetYardTests --smoke-lifecycle)
        add_test(NAME idle-frames COMMAND DeskPetYardTests --smoke-idle)
        add_test(NAME pet-menu-frenzy COMMAND DeskPetYardTests --smoke-frenzy)
        add_test(NAME frenzy-turn-spacing COMMAND DeskPetYardTests --smoke-frenzy-turns)
        add_test(NAME frenzy-dragged-home COMMAND DeskPetYardTests --smoke-frenzy-left)
        add_test(NAME edge-run-from-right COMMAND DeskPetYardTests --smoke-edge-run)
        add_test(NAME edge-run-from-left COMMAND DeskPetYardTests --smoke-edge-run-left)
        set_tests_properties(prototype-smoke yard-management automatic-neighborhood loopback-visit loopback-dog loopback-cat loopback-dragon loopback-snake loopback-mouse loopback-rooster loopback-rabbit loopback-pig first-adoption process-lifecycle idle-frames pet-menu-frenzy frenzy-turn-spacing frenzy-dragged-home edge-run-from-right edge-run-from-left
            PROPERTIES TIMEOUT 25 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        set_tests_properties(pet-menu-frenzy frenzy-dragged-home edge-run-from-right edge-run-from-left PROPERTIES TIMEOUT 75)
    endif()
endif()
