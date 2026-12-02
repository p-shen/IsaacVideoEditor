cmake_minimum_required(VERSION 3.21)
project(IsaacVideoEditor VERSION 0.8 LANGUAGES CXX)
set(ISAAC_APP_VERSION "${PROJECT_VERSION}" CACHE STRING "Application version (GitHub release tag)")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Widgets Quick Qml QuickControls2 Network)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MLT REQUIRED IMPORTED_TARGET mlt++-7)

add_library(isaac_core
    src/performance.cpp
    src/encoding.cpp
    src/gpu_pipeline.cpp
    src/runtime_paths.cpp
    src/export_job.cpp
    src/subtitle_job.cpp
    src/subtitle_job.h
    src/project.cpp
    src/transition_presets.cpp
    src/captions.cpp
    src/text_style.cpp
    src/visual_transform.cpp
    src/visual_model.cpp
    src/visual_renderer.cpp
    src/text_renderer.cpp
    src/mlt_engine.cpp
    src/preview_cache.cpp
)
target_include_directories(isaac_core PUBLIC src)
target_link_libraries(isaac_core PUBLIC Qt6::Core Qt6::Gui PkgConfig::MLT)
if(APPLE)
    target_link_libraries(isaac_core PRIVATE "-framework CoreFoundation")
endif()
if(WIN32)
    target_link_libraries(isaac_core PRIVATE psapi)
endif()

add_library(isaac_ui
    src/dji_slo_recovery.cpp
    src/performance_report.cpp
    src/recovery_store.cpp
    src/editor_jobs.cpp
    src/editor_controller.cpp
    src/composition_controller.cpp
    src/caption_controller.cpp
    src/subtitle_controller.cpp
    src/subtitle_models.cpp
    src/caption_model.cpp
    src/preview.cpp
    src/preview_item.cpp
    src/quick_timeline.cpp
    src/media_cache.cpp
    src/qml_registration.cpp
    src/update_checker.cpp
    src/update_package.cpp
)
target_include_directories(isaac_ui PUBLIC src)
target_link_libraries(isaac_ui PUBLIC isaac_core Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::Widgets Qt6::Network)

add_executable(IsaacVideoEditor src/main.cpp src/theme.cpp assets/assets.qrc qml/qml.qrc)
add_executable(IsaacVideoEditorUpdater src/update_installer.cpp)
if(WIN32)
    set_target_properties(IsaacVideoEditorUpdater PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_libraries(IsaacVideoEditorUpdater PRIVATE shell32)
    if(MINGW)
        target_link_options(IsaacVideoEditorUpdater PRIVATE -municode -static -static-libgcc -static-libstdc++)
    endif()
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(IsaacVideoEditorUpdater PRIVATE -static-libgcc -static-libstdc++)
endif()
add_dependencies(IsaacVideoEditor IsaacVideoEditorUpdater)
target_link_libraries(IsaacVideoEditor PRIVATE isaac_ui)
if(WIN32)
    # MLT and the native audio worker receive UTF-8 filenames through narrow APIs.
    set(ISAAC_WINDOWS_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/assets/windows-utf8.manifest")
    if(MSVC)
        target_link_options(IsaacVideoEditor PRIVATE "/MANIFEST:EMBED" "/MANIFESTINPUT:${ISAAC_WINDOWS_MANIFEST}")
    else()
        enable_language(RC)
        configure_file(assets/windows-manifest.rc.in "${CMAKE_CURRENT_BINARY_DIR}/windows-manifest.rc" @ONLY)
        target_sources(IsaacVideoEditor PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/windows-manifest.rc")
    endif()
endif()
set(ISAAC_WHISPER_RUNTIME_DIR "" CACHE PATH "Prepared standalone Whisper runtime (packaging/prepare-whisper.py)")
if(ISAAC_WHISPER_RUNTIME_DIR)
    if(WIN32)
        set(ISAAC_WHISPER_CLI whisper-cli.exe)
    else()
        set(ISAAC_WHISPER_CLI whisper-cli)
    endif()
    if(NOT EXISTS "${ISAAC_WHISPER_RUNTIME_DIR}/${ISAAC_WHISPER_CLI}" OR NOT EXISTS "${ISAAC_WHISPER_RUNTIME_DIR}/runtime.json")
        message(FATAL_ERROR "Prepare the complete Whisper runtime before setting ISAAC_WHISPER_RUNTIME_DIR")
    endif()
    if(APPLE)
        set(ISAAC_WHISPER_DESTINATION "$<TARGET_FILE_DIR:IsaacVideoEditor>/../Resources/subtitles")
    else()
        set(ISAAC_WHISPER_DESTINATION "$<TARGET_FILE_DIR:IsaacVideoEditor>/subtitles")
    endif()
    add_custom_command(TARGET IsaacVideoEditor POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${ISAAC_WHISPER_RUNTIME_DIR}" "${ISAAC_WHISPER_DESTINATION}"
        VERBATIM)
    set_property(TARGET IsaacVideoEditor APPEND PROPERTY LINK_DEPENDS "${ISAAC_WHISPER_RUNTIME_DIR}/runtime.json")
endif()
target_compile_definitions(IsaacVideoEditor PRIVATE ISAAC_APP_VERSION="${ISAAC_APP_VERSION}")
if(APPLE)
    set_property(TARGET IsaacVideoEditor APPEND PROPERTY LINK_DEPENDS "$<TARGET_FILE:IsaacVideoEditorUpdater>")
    add_custom_command(TARGET IsaacVideoEditor POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:IsaacVideoEditorUpdater>"
            "$<TARGET_BUNDLE_DIR:IsaacVideoEditor>/Contents/MacOS/IsaacVideoEditorUpdater"
        VERBATIM)
    target_sources(IsaacVideoEditor PRIVATE assets/IsaacVideoEditor.icns)
    set_source_files_properties(assets/IsaacVideoEditor.icns PROPERTIES
        MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(IsaacVideoEditor PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "IsaacVideoEditor"
        MACOSX_BUNDLE_GUI_IDENTIFIER "local.isaacvideo.editor"
        MACOSX_BUNDLE_ICON_FILE "IsaacVideoEditor.icns"
    )
    # Finder displays the bundle folder date, which linking alone does not update.
    add_custom_command(TARGET IsaacVideoEditor POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E touch "$<TARGET_BUNDLE_DIR:IsaacVideoEditor>"
        VERBATIM)
endif()

include(CTest)
if(BUILD_TESTING)
find_package(Qt6 6.6 REQUIRED COMPONENTS Test)
add_executable(dji_slo_recovery_test tests/dji_slo_recovery_test.cpp)
target_link_libraries(dji_slo_recovery_test PRIVATE isaac_ui Qt6::Test)
add_test(NAME dji_slo_recovery_test COMMAND dji_slo_recovery_test)
set_tests_properties(dji_slo_recovery_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
add_executable(dji_slo_gui_test tests/dji_slo_gui_test.cpp src/theme.cpp assets/assets.qrc)
target_link_libraries(dji_slo_gui_test PRIVATE isaac_ui Qt6::Test)
add_test(NAME dji_slo_gui_test COMMAND dji_slo_gui_test)
set_tests_properties(dji_slo_gui_test PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;SDL_AUDIODRIVER=dummy")
add_executable(subtitle_models_test tests/subtitle_models_test.cpp src/subtitle_models.cpp)
target_include_directories(subtitle_models_test PRIVATE src)
target_link_libraries(subtitle_models_test PRIVATE Qt6::Network Qt6::Test)
add_test(NAME subtitle_models_test COMMAND subtitle_models_test)
add_executable(subtitle_controller_test tests/subtitle_controller_test.cpp src/theme.cpp assets/assets.qrc)
target_link_libraries(subtitle_controller_test PRIVATE isaac_ui Qt6::Test)
add_dependencies(subtitle_controller_test IsaacVideoEditor)
add_test(NAME subtitle_controller_test COMMAND subtitle_controller_test)
set_tests_properties(subtitle_controller_test PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SDL_AUDIODRIVER=dummy")
add_executable(subtitle_job_test tests/subtitle_job_test.cpp)
target_link_libraries(subtitle_job_test PRIVATE isaac_core Qt6::Widgets Qt6::Test)
add_test(NAME subtitle_job_test COMMAND subtitle_job_test)
set_tests_properties(subtitle_job_test PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SDL_AUDIODRIVER=dummy")
add_executable(performance_test tests/performance_test.cpp)
target_link_libraries(performance_test PRIVATE isaac_core Qt6::Test)
add_test(NAME performance_test COMMAND performance_test)
add_executable(performance_report_test tests/performance_report_test.cpp)
target_link_libraries(performance_report_test PRIVATE isaac_core Qt6::Test)
add_dependencies(performance_report_test IsaacVideoEditor)
add_test(NAME performance_report_test COMMAND performance_report_test)
set_tests_properties(performance_report_test PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SDL_AUDIODRIVER=dummy")
add_executable(encoding_test tests/encoding_test.cpp)
target_link_libraries(encoding_test PRIVATE isaac_core Qt6::Test)
add_test(NAME encoding_test COMMAND encoding_test)
add_executable(gpu_pipeline_test tests/gpu_pipeline_test.cpp)
target_link_libraries(gpu_pipeline_test PRIVATE isaac_core Qt6::Test)
add_test(NAME gpu_pipeline_test COMMAND gpu_pipeline_test)
set_tests_properties(gpu_pipeline_test PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SDL_AUDIODRIVER=dummy")
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME benchmark_performance_test COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/benchmark_performance_test.py" "$<TARGET_FILE:IsaacVideoEditor>")
    set_tests_properties(benchmark_performance_test PROPERTIES ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1")
    add_test(NAME update_installer_test COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/update_installer_test.py" "$<TARGET_FILE:IsaacVideoEditorUpdater>")
endif()

add_executable(update_checker_test tests/update_checker_test.cpp src/update_checker.cpp src/update_package.cpp)
target_include_directories(update_checker_test PRIVATE src)
target_link_libraries(update_checker_test PRIVATE Qt6::Network Qt6::Test)
add_test(NAME update_checker_test COMMAND update_checker_test)

add_executable(runtime_paths_test tests/runtime_paths_test.cpp src/runtime_paths.cpp)
target_include_directories(runtime_paths_test PRIVATE src)
target_link_libraries(runtime_paths_test PRIVATE Qt6::Core Qt6::Test)
add_test(NAME runtime_paths_test COMMAND runtime_paths_test)

add_executable(project_test tests/project_test.cpp)
target_link_libraries(project_test PRIVATE isaac_core Qt6::Test)
add_test(NAME project_test COMMAND project_test)

add_executable(clip_list_test tests/clip_list_test.cpp src/clip_list.cpp)
target_include_directories(clip_list_test PRIVATE src)
target_link_libraries(clip_list_test PRIVATE Qt6::Widgets Qt6::Test)
add_test(NAME clip_list_test COMMAND clip_list_test)
set_tests_properties(clip_list_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(transport_test tests/transport_test.cpp
    src/main_window.cpp src/preview.cpp src/clip_list.cpp src/timeline_widget.cpp assets/assets.qrc)
target_include_directories(transport_test PRIVATE src)
target_link_libraries(transport_test PRIVATE isaac_core Qt6::Widgets Qt6::Gui Qt6::Test)
add_test(NAME transport_test COMMAND transport_test)
set_tests_properties(transport_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(theme_test tests/theme_test.cpp src/theme.cpp)
target_sources(theme_test PRIVATE assets/assets.qrc)
target_include_directories(theme_test PRIVATE src)
target_link_libraries(theme_test PRIVATE Qt6::Widgets Qt6::Test)
add_test(NAME theme_test COMMAND theme_test)
set_tests_properties(theme_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(timeline_widget_test tests/timeline_widget_test.cpp src/timeline_widget.cpp)
target_include_directories(timeline_widget_test PRIVATE src)
target_link_libraries(timeline_widget_test PRIVATE isaac_core Qt6::Widgets Qt6::Test)
add_test(NAME timeline_widget_test COMMAND timeline_widget_test)
set_tests_properties(timeline_widget_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(rotation_engine_test tests/rotation_engine_test.cpp)
target_include_directories(rotation_engine_test PRIVATE src)
target_link_libraries(rotation_engine_test PRIVATE isaac_core Qt6::Gui Qt6::Test)
add_test(NAME rotation_engine_test COMMAND rotation_engine_test)

add_executable(media_info_test tests/media_info_test.cpp)
target_link_libraries(media_info_test PRIVATE isaac_core Qt6::Test)
add_test(NAME media_info_test COMMAND media_info_test)

add_executable(preview_cache_test tests/preview_cache_test.cpp)
target_link_libraries(preview_cache_test PRIVATE isaac_core Qt6::Test)
add_test(NAME preview_cache_test COMMAND preview_cache_test)

add_executable(preview_profile_test tests/preview_profile_test.cpp src/preview.cpp)
target_link_libraries(preview_profile_test PRIVATE isaac_core Qt6::Gui Qt6::Test)
add_test(NAME preview_profile_test COMMAND preview_profile_test)

foreach(test_name caption_controller_test caption_model_test caption_test source_browser_test editor_controller_test media_cache_test quick_timeline_test preview_async_test qml_shell_test text_overlay_test recovery_export_test recovery_store_test)
    add_executable(${test_name} tests/${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE isaac_ui Qt6::Test)
    add_test(NAME ${test_name} COMMAND ${test_name})
    set_tests_properties(${test_name} PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;SDL_AUDIODRIVER=dummy")
endforeach()
target_sources(qml_shell_test PRIVATE src/theme.cpp assets/assets.qrc)
add_executable(inspector_ux_test tests/inspector_ux_test.cpp src/theme.cpp assets/assets.qrc)
target_link_libraries(inspector_ux_test PRIVATE isaac_ui Qt6::Test)
add_test(NAME inspector_ux_test COMMAND inspector_ux_test)
set_tests_properties(inspector_ux_test PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;SDL_AUDIODRIVER=dummy")
target_sources(recovery_export_test PRIVATE assets/assets.qrc)
foreach(export_test recovery_export_test editor_controller_test caption_controller_test qml_shell_test)
    add_dependencies(${export_test} IsaacVideoEditor)
endforeach()
add_executable(export_job_test tests/export_job_test.cpp assets/assets.qrc)
add_dependencies(export_job_test IsaacVideoEditor)
target_link_libraries(export_job_test PRIVATE isaac_core Qt6::Test)
add_test(NAME export_job_test COMMAND export_job_test)
set_tests_properties(export_job_test PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;SDL_AUDIODRIVER=dummy")

add_executable(interactions_integration_test tests/interactions_integration_test.cpp)
target_link_libraries(interactions_integration_test PRIVATE isaac_ui Qt6::Test)
add_dependencies(interactions_integration_test IsaacVideoEditor)
add_test(NAME interactions_integration_test COMMAND interactions_integration_test)
set_tests_properties(interactions_integration_test PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;SDL_AUDIODRIVER=dummy")

add_executable(audio_transition_test tests/audio_transition_test.cpp)
add_dependencies(audio_transition_test IsaacVideoEditor)
target_link_libraries(audio_transition_test PRIVATE isaac_ui Qt6::Test)
add_test(NAME audio_transition_test COMMAND audio_transition_test)
set_tests_properties(audio_transition_test PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;SDL_AUDIODRIVER=dummy")

add_executable(transition_test tests/transition_test.cpp)
target_link_libraries(transition_test PRIVATE isaac_ui Qt6::Test)
add_test(NAME transition_test COMMAND transition_test)
set_tests_properties(transition_test PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;SDL_AUDIODRIVER=dummy")

add_executable(composition_test tests/composition_test.cpp)
target_link_libraries(composition_test PRIVATE isaac_ui Qt6::Test)
add_test(NAME composition_test COMMAND composition_test)
add_executable(composition_controller_test tests/composition_controller_test.cpp)
target_link_libraries(composition_controller_test PRIVATE isaac_ui Qt6::Test)
add_test(NAME composition_controller_test COMMAND composition_controller_test)
set_tests_properties(composition_controller_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;SDL_AUDIODRIVER=dummy")

# Routine tests use software encoders; hardware acceptance remains opt-in.
get_property(isaac_tests DIRECTORY PROPERTY TESTS)
set_property(TEST ${isaac_tests} APPEND PROPERTY ENVIRONMENT "ISAAC_DISABLE_HARDWARE_ENCODING=1")
endif()
