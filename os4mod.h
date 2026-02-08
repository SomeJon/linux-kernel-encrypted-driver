#ifndef OS4MOD_H
#define OS4MOD_H

#include <linux/ioctl.h>


#define MAJOR_NUM 244

#define IOCTL_XOR_KEY _IOW(MAJOR_NUM, 0, unsigned char)

#endif /* OS4MOD_H */