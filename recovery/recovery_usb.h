#ifndef RECOVERY_USB_H
#define RECOVERY_USB_H

int recovery_usb_active(void);
int recovery_usb_toggle(void);
int recovery_usb_stop(void);
const char *recovery_usb_error_step(void);

#endif
