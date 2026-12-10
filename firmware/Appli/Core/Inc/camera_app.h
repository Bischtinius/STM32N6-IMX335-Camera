#ifndef CAMERA_APP_H
#define CAMERA_APP_H

#include <stdbool.h>

/** Initialize the camera workflow; show an error and return false on failure. */
bool camera_app_init(void);

/** Update the ISP and handle a debounced button press. */
void camera_app_poll(void);

/** Show a persistent initialization or unrecoverable camera error. */
void camera_app_fatal(void);

#endif
