#ifndef CAMERA_TRANSFER_H
#define CAMERA_TRANSFER_H

#include <stdbool.h>
#include <stdint.h>
#include "camera_preprocess.h"

/** Initialize the ST-LINK virtual COM port for camera results. */
bool camera_transfer_init(void);

/** Send a result and return true only after acknowledgment of its save.
 * Call service between bounded writes and while waiting for acknowledgment.
 * The optional callback must return promptly and must not use this UART.
 */
bool camera_transfer_send(uint32_t id, const uint8_t image[CAMERA_IMAGE_BYTES],
                          const uint16_t histogram[3][256], void (*service)(void));

#endif
