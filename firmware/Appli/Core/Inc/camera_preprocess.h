#ifndef CAMERA_PREPROCESS_H
#define CAMERA_PREPROCESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CAMERA_IMAGE_SIDE 64U
#define CAMERA_IMAGE_BYTES (CAMERA_IMAGE_SIDE * CAMERA_IMAGE_SIDE * 3U)

/* The caller supplies width*3 <= stride and height*64*3 workspace bytes.
 * The input is upright, row-major RGB888. Odd crop margins favor top/left.
 */
bool camera_preprocess(const uint8_t *frame, uint16_t width, uint16_t height,
                       size_t stride, uint8_t *workspace, size_t workspace_size,
                       uint8_t output[CAMERA_IMAGE_BYTES]);

/* Count the RGB values in one processed image; each channel totals 4096. */
void camera_histogram(const uint8_t image[CAMERA_IMAGE_BYTES], uint16_t counts[3][256]);

#endif
