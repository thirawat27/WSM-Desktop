add_executable(wsm_core_tests wsm_core_tests.cpp)
target_link_libraries(wsm_core_tests PRIVATE
    wsm-core
    wsm-compositor
    wsm-services
    wsm-appman
)
add_test(NAME wsm_core_tests COMMAND wsm_core_tests)

add_executable(wsm_app_sync_tests wsm_app_sync_tests.cpp ../src/wsm-runtime/src/runtime_password.cpp)
target_link_libraries(wsm_app_sync_tests PRIVATE wsm-appman)
target_compile_definitions(wsm_app_sync_tests PRIVATE WSM_TEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/setup_assistant")
add_test(NAME wsm_app_sync_tests COMMAND wsm_app_sync_tests)

add_executable(wsm_qmp_input_tests wsm_qmp_input_tests.cpp)
add_executable(wsm_child_process_tests wsm_child_process_tests.cpp)
target_link_libraries(wsm_child_process_tests PRIVATE wsm-appman)
add_test(NAME wsm_child_process_tests COMMAND wsm_child_process_tests)
target_link_libraries(wsm_qmp_input_tests PRIVATE wsm-core)
add_test(NAME wsm_qmp_input_tests COMMAND wsm_qmp_input_tests)

add_executable(wsm_fullscreen_tests wsm_fullscreen_tests.cpp)
target_link_libraries(wsm_fullscreen_tests PRIVATE wsm-compositor)
target_include_directories(wsm_fullscreen_tests PRIVATE ../src/wsm-runtime/include)
add_test(NAME wsm_fullscreen_tests COMMAND wsm_fullscreen_tests)

add_executable(wsm_qmp_inheritance_tests wsm_qmp_inheritance_tests.cpp)
target_link_libraries(wsm_qmp_inheritance_tests PRIVATE wsm-core)
add_test(NAME wsm_qmp_inheritance_tests COMMAND wsm_qmp_inheritance_tests)

add_executable(wsm_runtime_storage_tests wsm_runtime_storage_tests.cpp)
target_link_libraries(wsm_runtime_storage_tests PRIVATE wsm-appman)
add_test(NAME wsm_runtime_storage_tests COMMAND wsm_runtime_storage_tests)

add_executable(wsm_macos27_tests wsm_macos27_tests.cpp)
target_include_directories(wsm_macos27_tests PRIVATE ../src/wsm-runtime/include)
add_test(NAME wsm_macos27_tests COMMAND wsm_macos27_tests)

find_program(WSM_TEST_BASH NAMES bash PATHS "${PROJECT_SOURCE_DIR}/toolchains/msys64/usr/bin" NO_DEFAULT_PATH)
if(WSM_TEST_BASH)
    add_executable(wsm_recovery_script_tests wsm_recovery_script_tests.cpp)
    target_link_libraries(wsm_recovery_script_tests PRIVATE wsm-appman)
    add_test(NAME wsm_recovery_script_tests COMMAND wsm_recovery_script_tests "${WSM_TEST_BASH}")
    add_test(NAME wsm_stage_installer_tests COMMAND "${WSM_TEST_BASH}"
        "${CMAKE_CURRENT_SOURCE_DIR}/wsm-stage-installer-tests.sh"
        "${PROJECT_SOURCE_DIR}/src/wsm-guest/provision/wsm-stage-installer.sh")
endif()

add_executable(wsm_window_list_tests wsm_window_list_tests.cpp)
target_include_directories(wsm_window_list_tests PRIVATE ../src/wsm-runtime/include)
add_test(NAME wsm_window_list_tests COMMAND wsm_window_list_tests)

add_executable(wsm_graphics_fallback_tests wsm_graphics_fallback_tests.cpp)
target_include_directories(wsm_graphics_fallback_tests PRIVATE ../src/wsm-runtime/include)
add_test(NAME wsm_graphics_fallback_tests COMMAND wsm_graphics_fallback_tests)

add_executable(wsm_desktop_mode_tests wsm_desktop_mode_tests.cpp)
target_include_directories(wsm_desktop_mode_tests PRIVATE ../src/wsm-runtime/include)
add_test(NAME wsm_desktop_mode_tests COMMAND wsm_desktop_mode_tests)

add_executable(wsm_host_timezone_tests wsm_host_timezone_tests.cpp)
target_include_directories(wsm_host_timezone_tests PRIVATE ../src/wsm-runtime/include)
add_test(NAME wsm_host_timezone_tests COMMAND wsm_host_timezone_tests)

add_executable(wsm_share_server_tests wsm_share_server_tests.cpp)
target_link_libraries(wsm_share_server_tests PRIVATE wsm-appman)
add_test(NAME wsm_share_server_tests COMMAND wsm_share_server_tests)

add_executable(wsm_uvc_device_tests wsm_uvc_device_tests.cpp)
target_include_directories(wsm_uvc_device_tests PRIVATE ../src/wsm-usb/include)
add_test(NAME wsm_uvc_device_tests COMMAND wsm_uvc_device_tests)

add_executable(wsm_usb_bridge_tests wsm_usb_bridge_tests.cpp)
target_link_libraries(wsm_usb_bridge_tests PRIVATE wsm-appman)
add_test(NAME wsm_usb_bridge_tests COMMAND wsm_usb_bridge_tests)

add_executable(wsm_api_access_tests wsm_api_access_tests.cpp)
target_include_directories(wsm_api_access_tests PRIVATE ../src/wsm-runtime/include)
add_test(NAME wsm_api_access_tests COMMAND wsm_api_access_tests)

add_executable(wsm_download_accelerator_tests wsm_download_accelerator_tests.cpp ../src/wsm-runtime/src/download_accelerator.cpp)
target_include_directories(wsm_download_accelerator_tests PRIVATE ../src/wsm-runtime/include)
target_link_libraries(wsm_download_accelerator_tests PRIVATE ws2_32)
add_test(NAME wsm_download_accelerator_tests COMMAND wsm_download_accelerator_tests)

add_executable(wsm_clipboard_tests wsm_clipboard_tests.cpp)
target_link_libraries(wsm_clipboard_tests PRIVATE wsm-services)
add_test(NAME wsm_clipboard_tests COMMAND wsm_clipboard_tests)

add_executable(wsm_service_port_tests wsm_service_port_tests.cpp)
target_include_directories(wsm_service_port_tests PRIVATE ../src/wsm-runtime/include)
add_test(NAME wsm_service_port_tests COMMAND wsm_service_port_tests)

add_executable(wsm_webdav_tests wsm_webdav_tests.cpp)
target_link_libraries(wsm_webdav_tests PRIVATE wsm-appman ws2_32)
add_test(NAME wsm_webdav_tests COMMAND wsm_webdav_tests)

add_executable(wsm_event_log_tests wsm_event_log_tests.cpp)
target_link_libraries(wsm_event_log_tests PRIVATE wsm-core)
add_test(NAME wsm_event_log_tests COMMAND wsm_event_log_tests)
