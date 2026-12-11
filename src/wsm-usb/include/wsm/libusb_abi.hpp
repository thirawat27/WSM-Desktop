#pragma once
// The part of libusb 1.0's binary interface that QEMU uses, written out from its public API.
#include <cstddef>
#include <cstdint>

struct libusb_context;
struct libusb_device;
struct libusb_device_handle;

struct libusb_device_descriptor {
    uint8_t bLength, bDescriptorType; uint16_t bcdUSB;
    uint8_t bDeviceClass, bDeviceSubClass, bDeviceProtocol, bMaxPacketSize0;
    uint16_t idVendor, idProduct, bcdDevice;
    uint8_t iManufacturer, iProduct, iSerialNumber, bNumConfigurations;
};
struct libusb_endpoint_descriptor {
    uint8_t bLength, bDescriptorType, bEndpointAddress, bmAttributes; uint16_t wMaxPacketSize;
    uint8_t bInterval, bRefresh, bSynchAddress;
    const unsigned char* extra; int extra_length;
};
struct libusb_interface_descriptor {
    uint8_t bLength, bDescriptorType, bInterfaceNumber, bAlternateSetting, bNumEndpoints;
    uint8_t bInterfaceClass, bInterfaceSubClass, bInterfaceProtocol, iInterface;
    const libusb_endpoint_descriptor* endpoint; const unsigned char* extra; int extra_length;
};
struct libusb_interface { const libusb_interface_descriptor* altsetting; int num_altsetting; };
struct libusb_config_descriptor {
    uint8_t bLength, bDescriptorType; uint16_t wTotalLength;
    uint8_t bNumInterfaces, bConfigurationValue, iConfiguration, bmAttributes, MaxPower;
    const libusb_interface* interface_;                  // "interface" is a macro of Windows
    const unsigned char* extra; int extra_length;
};

enum libusb_error {
    LIBUSB_ERROR_INVALID_PARAM = -2, LIBUSB_ERROR_ACCESS = -3, LIBUSB_ERROR_NO_DEVICE = -4,
    LIBUSB_ERROR_NOT_FOUND = -5, LIBUSB_ERROR_OVERFLOW = -8, LIBUSB_ERROR_NOT_SUPPORTED = -12, LIBUSB_ERROR_OTHER = -99,
};
enum libusb_transfer_type : unsigned char { LIBUSB_TRANSFER_TYPE_CONTROL = 0, LIBUSB_TRANSFER_TYPE_BULK = 2 };
enum libusb_transfer_status : int {
    LIBUSB_TRANSFER_COMPLETED, LIBUSB_TRANSFER_ERROR, LIBUSB_TRANSFER_TIMED_OUT, LIBUSB_TRANSFER_CANCELLED,
    LIBUSB_TRANSFER_STALL, LIBUSB_TRANSFER_NO_DEVICE, LIBUSB_TRANSFER_OVERFLOW,
};
struct libusb_iso_packet_descriptor { unsigned length, actual_length; libusb_transfer_status status; };
struct libusb_transfer {
    libusb_device_handle* dev_handle;
    uint8_t flags; unsigned char endpoint, type; unsigned timeout;
    libusb_transfer_status status; int length, actual_length;
    void (*callback)(libusb_transfer*); void* user_data; unsigned char* buffer;
    int num_iso_packets; libusb_iso_packet_descriptor iso_packet_desc[1];
};
static_assert(sizeof(libusb_device_descriptor) == 18);
static_assert(offsetof(libusb_endpoint_descriptor, extra) == 16 && offsetof(libusb_interface_descriptor, endpoint) == 16);
static_assert(offsetof(libusb_config_descriptor, interface_) == 16);
static_assert(offsetof(libusb_transfer, callback) == 32 && offsetof(libusb_transfer, iso_packet_desc) == 60);
