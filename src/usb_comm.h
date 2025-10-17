#ifndef USB_COMM_H
#define USB_COMM_H

#include <stdint.h>
#include <libusb-1.0/libusb.h>

/* USB protocol constants from LIRC driver */
#define MAX_USB_FRAG_SIZE 56
#define MAX_USB_PACKET_SIZE 1024
#define MAX_USB_PACKET_IDX 15
#define MAX_CMD_ID 0x7F
#define PACK_START_SIGN 0x5453  // "ST"
#define PACK_END_SIGN 0x4E45    // "EN"
#define WRITE_PIPE_ID 1
#define READ_PIPE_ID 0x81
#define WRITE_REPORT_ID 2
#define READ_REPORT_ID 1

/* Device commands */
#define CMD_UNKNOWN 'H'
#define CMD_VERSION 'V'
#define CMD_IDLE_MODE 'L'
#define CMD_SEND_MODE 'S'
#define CMD_RECV_MODE 'R'
#define CMD_DATA 'D'
#define CMD_OUTPUT 'O'
#define CMD_CANCEL 'C'

/* Device states */
#define STATE_IDLE 3
#define STATE_SEND 9
#define STATE_RECV 19

/* USB packet structures */
#pragma pack(1)

typedef struct {
    uint8_t report_id;
    uint8_t frag_size;
    uint8_t packet_idx;
    uint8_t frag_count;
    uint8_t frag_idx;
} usb_report_header_t;

typedef struct {
    uint16_t start_sign;
    uint8_t cmd_id;
    uint8_t cmd_type;
    uint16_t end_sign;
} usb_cmd_packet_t;

typedef struct {
    uint16_t start_sign;
    uint8_t cmd_id;
    uint8_t cmd_type;
    uint8_t ir_freq_id;
} usb_ir_packet_header_t;

typedef struct {
    uint8_t version_char;
    uint8_t version_int;
    uint8_t version_guid[0x24];
    uint8_t state;
} usb_version_packet_t;

#pragma pack()

/* USB communication functions */
int usb_init_device(libusb_device_handle **handle, struct libusb_endpoint_descriptor *ep_in, 
                   struct libusb_endpoint_descriptor *ep_out);
void usb_cleanup_device(libusb_device_handle *handle);

int usb_send_command(libusb_device_handle *handle, struct libusb_endpoint_descriptor *ep_out,
                    uint8_t cmd_type, uint8_t cmd_id);
int usb_send_ir_data(libusb_device_handle *handle, struct libusb_endpoint_descriptor *ep_out,
                    uint8_t freq_id, const uint8_t *data, int data_size, uint8_t cmd_id);
int usb_receive_response(libusb_device_handle *handle, struct libusb_endpoint_descriptor *ep_in,
                        uint8_t *buffer, int buffer_size, int timeout_ms);

uint8_t usb_get_next_cmd_id(void);

#endif /* USB_COMM_H */