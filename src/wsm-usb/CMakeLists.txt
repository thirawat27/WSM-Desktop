# Goes next to QEMU as libusb-1.0.dll; the real libusb there becomes wsm-libusb.dll.
# Built under its own name, so nothing in build/bin takes it for libusb by accident.
add_library(wsm-usb SHARED src/libusb_shim.cpp src/camera_capture.cpp)
target_include_directories(wsm-usb PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(wsm-usb PRIVATE mf mfplat mfreadwrite mfuuid ole32 cfgmgr32)
# QEMU's folder has no Visual C++ runtime.
set_property(TARGET wsm-usb PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
