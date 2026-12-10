#ifndef CAMERA_CAPTURE_H
#define CAMERA_CAPTURE_H

#include <stdbool.h>
#include <stdint.h>

#define CAMERA_FRAME_WIDTH 320U
#define CAMERA_FRAME_HEIGHT 240U
#define CAMERA_FRAME_STRIDE (CAMERA_FRAME_WIDTH * 3U)
#define CAMERA_FRAME_BYTES (CAMERA_FRAME_STRIDE * CAMERA_FRAME_HEIGHT)

/** Initialize the sensor and start the ISP preview stream. */
bool camera_capture_init(void);

/** Update the ISP while idle or waiting for a frame. */
bool camera_capture_poll(void);

/** Capture into a borrowed buffer valid until the next capture, or return NULL.
 * Optionally service work while waiting.
 */
const uint8_t *camera_capture_frame(void (*service)(void));

#endif
