#include "usb_comm.h"
#include "tiqiaa_driver.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

static uint8_t current_cmd_id = 1;
static uint8_t current_packet_idx = 0;

static int find_device_endpoints(libusb_device *dev, struct libusb_endpoint_descriptor *ep_in,
                                struct libusb_endpoint_descriptor *ep_out);
static int send_fragmented_data(libusb_device_handle *handle, struct libusb_endpoint_descriptor *ep_out,
                               const void *data, int size);

int usb_init_device(libusb_device_handle **handle, struct libusb_endpoint_descriptor *ep_in,
                   struct libusb_endpoint_descriptor *ep_out) {
    libusb_device **device_list;
    libusb_device *target_device = NULL;
    struct libusb_device_descriptor desc;
    ssize_t device_count;
    int result = -1;

    if (libusb_init(NULL) < 0) {
        fprintf(stderr, "Failed to initialize libusb\n");
        return -1;
    }

    device_count = libusb_get_device_list(NULL, &device_list);
    if (device_count < 0) {
        fprintf(stderr, "Failed to get device list\n");
        libusb_exit(NULL);
        return -1;
    }

    /* Find the Tiqiaa device */
    for (ssize_t i = 0; i < device_count; i++) {
        if (libusb_get_device_descriptor(device_list[i], &desc) == 0) {
            if (desc.idVendor == TIQIAA_VENDOR_ID && desc.idProduct == TIQIAA_PRODUCT_ID) {
                target_device = device_list[i];
                break;
            }
        }
    }

    if (!target_device) {
        fprintf(stderr, "Tiqiaa device not found\n");
        goto cleanup;
    }

    /* Open the device */
    if (libusb_open(target_device, handle) != 0) {
        fprintf(stderr, "Failed to open device\n");
        goto cleanup;
    }

    /* Find endpoints */
    if (!find_device_endpoints(target_device, ep_in, ep_out)) {
        fprintf(stderr, "Failed to find device endpoints\n");
        libusb_close(*handle);
        *handle = NULL;
        goto cleanup;
    }

    /* Claim interface */
    if (libusb_claim_interface(*handle, 0) != 0) {
        fprintf(stderr, "Failed to claim interface\n");
        libusb_close(*handle);
        *handle = NULL;
        goto cleanup;
    }

    result = 0;

cleanup:
    libusb_free_device_list(device_list, 1);
    if (result != 0) {
        libusb_exit(NULL);
    }
    return result;
}

void usb_cleanup_device(libusb_device_handle *handle) {
    if (handle) {
        libusb_release_interface(handle, 0);
        libusb_close(handle);
    }
    libusb_exit(NULL);
}

static int find_device_endpoints(libusb_device *dev, struct libusb_endpoint_descriptor *ep_in,
                                struct libusb_endpoint_descriptor *ep_out) {
    struct libusb_device_descriptor ddesc;
    struct libusb_config_descriptor *cdesc;
    struct libusb_interface_descriptor idesc;

    if (libusb_get_device_descriptor(dev, &ddesc) != 0) {
        return 0;
    }

    if (libusb_get_config_descriptor(dev, 0, &cdesc) != 0) {
        return 0;
    }

    if (ddesc.bNumConfigurations != 1 || cdesc->bNumInterfaces != 1 ||
        cdesc->interface[0].num_altsetting != 1) {
        libusb_free_config_descriptor(cdesc);
        return 0;
    }

    idesc = cdesc->interface[0].altsetting[0];
    if (idesc.bNumEndpoints != 2) {
        libusb_free_config_descriptor(cdesc);
        return 0;
    }

    /* Find IN and OUT endpoints */
    int found_in = 0, found_out = 0;
    for (int i = 0; i < 2; i++) {
        const struct libusb_endpoint_descriptor *ep = &idesc.endpoint[i];
        
        if ((ep->bmAttributes & LIBUSB_TRANSFER_TYPE_MASK) == LIBUSB_TRANSFER_TYPE_BULK) {
            if ((ep->bEndpointAddress & LIBUSB_ENDPOINT_DIR_MASK) == LIBUSB_ENDPOINT_IN) {
                *ep_in = *ep;
                found_in = 1;
            } else {
                *ep_out = *ep;
                found_out = 1;
            }
        }
    }

    libusb_free_config_descriptor(cdesc);
    return found_in && found_out;
}

uint8_t usb_get_next_cmd_id(void) {
    if (current_cmd_id < MAX_CMD_ID) {
        current_cmd_id++;
    } else {
        current_cmd_id = 1;
    }
    return current_cmd_id;
}

int usb_send_command(libusb_device_handle *handle, struct libusb_endpoint_descriptor *ep_out,
                    uint8_t cmd_type, uint8_t cmd_id) {
    usb_cmd_packet_t packet;
    
    packet.start_sign = PACK_START_SIGN;
    packet.cmd_type = cmd_type;
    packet.cmd_id = cmd_id;
    packet.end_sign = PACK_END_SIGN;
    
    return send_fragmented_data(handle, ep_out, &packet, sizeof(packet));
}

int usb_send_ir_data(libusb_device_handle *handle, struct libusb_endpoint_descriptor *ep_out,
                    uint8_t freq_id, const uint8_t *data, int data_size, uint8_t cmd_id) {
    uint8_t packet_buffer[MAX_USB_PACKET_SIZE];
    usb_ir_packet_header_t *header = (usb_ir_packet_header_t *)packet_buffer;
    int packet_size = sizeof(usb_ir_packet_header_t);

    printf("DEBUG: IR data_size=%d, total_packet_size=%d, max_size=%d\n", 
           data_size, data_size + packet_size + sizeof(uint16_t), MAX_USB_PACKET_SIZE);
    if (data_size < 0 || (data_size + packet_size + sizeof(uint16_t)) > MAX_USB_PACKET_SIZE) {
        printf("DEBUG: Packet too large!\n");
        return -1;
    }

    header->start_sign = PACK_START_SIGN;
    header->cmd_type = CMD_DATA;
    header->cmd_id = cmd_id;
    header->ir_freq_id = freq_id;

    memcpy(packet_buffer + packet_size, data, data_size);
    packet_size += data_size;

    *(uint16_t *)(packet_buffer + packet_size) = PACK_END_SIGN;
    packet_size += sizeof(uint16_t);

    return send_fragmented_data(handle, ep_out, packet_buffer, packet_size);
}

static int send_fragmented_data(libusb_device_handle *handle, struct libusb_endpoint_descriptor *ep_out,
                               const void *data, int size) {
    uint8_t fragment_buffer[61];
    usb_report_header_t *header = (usb_report_header_t *)fragment_buffer;
    int bytes_sent = 0;
    int fragment_idx = 0;
    int transferred;

    if (size <= 0 || size > MAX_USB_PACKET_SIZE) {
        return -1;
    }

    memset(fragment_buffer, 0, sizeof(fragment_buffer));
    header->report_id = WRITE_REPORT_ID;
    header->frag_count = size / MAX_USB_FRAG_SIZE;
    if ((size % MAX_USB_FRAG_SIZE) != 0) {
        header->frag_count++;
    }

    current_packet_idx++;
    if (current_packet_idx > MAX_USB_PACKET_IDX) {
        current_packet_idx = 1;
    }
    header->packet_idx = current_packet_idx;

    while (bytes_sent < size) {
        fragment_idx++;
        header->frag_idx = fragment_idx;
        
        int fragment_size = size - bytes_sent;
        if (fragment_size > MAX_USB_FRAG_SIZE) {
            fragment_size = MAX_USB_FRAG_SIZE;
        }
        
        header->frag_size = fragment_size + 3;
        memcpy(fragment_buffer + sizeof(usb_report_header_t),
               ((const uint8_t *)data) + bytes_sent, fragment_size);

        int result = libusb_bulk_transfer(handle, ep_out->bEndpointAddress,
                                        fragment_buffer,
                                        fragment_size + sizeof(usb_report_header_t),
                                        &transferred, 1000);
        if (result != 0) {
            fprintf(stderr, "USB transfer failed: %s\n", libusb_error_name(result));
            return -1;
        }

        bytes_sent += fragment_size;
    }

    return 0;
}

int usb_receive_response(libusb_device_handle *handle, struct libusb_endpoint_descriptor *ep_in,
                        uint8_t *buffer, int buffer_size, int timeout_ms) {
    uint8_t fragment_buffer[63];
    usb_report_header_t *header = (usb_report_header_t *)fragment_buffer;
    int transferred;
    uint8_t expected_fragments = 1;
    uint8_t received_fragments = 0;
    int total_received = 0;

    while (received_fragments < expected_fragments) {
        int result = libusb_bulk_transfer(handle, ep_in->bEndpointAddress,
                                        fragment_buffer, sizeof(fragment_buffer),
                                        &transferred, timeout_ms);
        
        if (result == LIBUSB_ERROR_TIMEOUT) {
            return 0; /* Timeout is acceptable for response reception */
        }
        
        if (result != 0) {
            fprintf(stderr, "USB receive failed: %s\n", libusb_error_name(result));
            return -1;
        }

        if (received_fragments == 0) {
            expected_fragments = header->frag_count;
        }
        
        received_fragments++;
        
        /* Extract data from fragment if buffer provided */
        if (buffer && buffer_size > 0) {
            int data_size = transferred - sizeof(usb_report_header_t);
            if (total_received + data_size <= buffer_size) {
                memcpy(buffer + total_received, 
                       fragment_buffer + sizeof(usb_report_header_t), data_size);
                total_received += data_size;
            }
        }
    }

    return total_received;
}