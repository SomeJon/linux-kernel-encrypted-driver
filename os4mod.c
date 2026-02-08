#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/slab.h>
#include <linux/uaccess.h>

#include "os4mod.h"

#define DEVICE_NAME "os4mod"

MODULE_LICENSE("GPL");

static int size = 0;
static int count = 0;
module_param(size, int, 0);
module_param(count, int, 0);

static char **device_buffers;

struct os4mod_private_data {
    unsigned char key;
};


static int device_open(struct inode *inode, struct file *filp)
{
    unsigned int minor = MINOR(inode->i_rdev);
    struct os4mod_private_data *priv;

    if (minor >= count) {
        printk(KERN_ERR "%s: Minor number %u is out of range. Max is %d.\n", DEVICE_NAME, minor, count - 1);
        return -ENODEV;
    }

    priv = kmalloc(sizeof(*priv), GFP_KERNEL);
    if (!priv) {
        printk(KERN_ERR "%s: Failed to allocate private data for open().\n", DEVICE_NAME);
        return -ENOMEM;
    }
    priv->key = 0xFF;
    filp->private_data = priv;

    printk(KERN_INFO "%s: Device minor %u opened.\n", DEVICE_NAME, minor);
    return 0;
}


static int device_release(struct inode *inode, struct file *filp)
{
    if (filp->private_data) {
        kfree(filp->private_data);
    }
    printk(KERN_INFO "%s: Device minor %u released.\n", DEVICE_NAME, MINOR(inode->i_rdev));
    return 0;
}


static ssize_t device_read(struct file *filp, char __user *buf, size_t len, loff_t *off)
{
    unsigned int minor = MINOR(filp->f_inode->i_rdev);
    struct os4mod_private_data *priv = filp->private_data;
    ssize_t bytes_to_read;
    char *temp_buf;
    int i;

    if (*off >= size) {
        printk(KERN_INFO "%s: Read at EOF for minor %u.\n", DEVICE_NAME, minor);
        return 0;
    }

    bytes_to_read = min(len, (size_t)(size - *off));
    temp_buf = kmalloc(bytes_to_read, GFP_KERNEL);
    if (!temp_buf) {
        printk(KERN_ERR "%s: Failed to allocate temp buffer for read.\n", DEVICE_NAME);
        return -ENOMEM;
    }

    memcpy(temp_buf, device_buffers[minor] + *off, bytes_to_read);
    for (i = 0; i < bytes_to_read; ++i) {
        temp_buf[i] ^= priv->key; // XOR Decrypt
    }

    if (copy_to_user(buf, temp_buf, bytes_to_read)) {
        printk(KERN_ERR "%s: Failed to copy data to user.\n", DEVICE_NAME);
        kfree(temp_buf);
        return -EFAULT;
    }

    kfree(temp_buf);
    *off += bytes_to_read;
    printk(KERN_INFO "%s: Read %zd bytes from minor %u.\n", DEVICE_NAME, bytes_to_read, minor);
    return bytes_to_read;
}

static ssize_t device_write(struct file *filp, const char __user *buf, size_t len, loff_t *off)
{
    unsigned int minor = MINOR(filp->f_inode->i_rdev);
    struct os4mod_private_data *priv = filp->private_data;
    ssize_t bytes_to_write;
    char *temp_buf;
    int i;

    if (*off >= size) {
        printk(KERN_WARNING "%s: Write attempt beyond end of device for minor %u.\n", DEVICE_NAME, minor);
        return -ENOSPC;
    }

    bytes_to_write = min(len, (size_t)(size - *off));
    temp_buf = kmalloc(bytes_to_write, GFP_KERNEL);
    if (!temp_buf) {
        printk(KERN_ERR "%s: Failed to allocate temp buffer for write.\n", DEVICE_NAME);
        return -ENOMEM;
    }

    if (copy_from_user(temp_buf, buf, bytes_to_write)) {
        printk(KERN_ERR "%s: Failed to copy data from user.\n", DEVICE_NAME);
        kfree(temp_buf);
        return -EFAULT;
    }

    for (i = 0; i < bytes_to_write; ++i) {
        temp_buf[i] ^= priv->key;
    }
    memcpy(device_buffers[minor] + *off, temp_buf, bytes_to_write);

    kfree(temp_buf);
    *off += bytes_to_write;
    printk(KERN_INFO "%s: Wrote %zd bytes to minor %u.\n", DEVICE_NAME, bytes_to_write, minor);
    return bytes_to_write;
}


static long device_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
    struct os4mod_private_data *priv = filp->private_data;

    if (cmd != IOCTL_XOR_KEY) {
        printk(KERN_WARNING "%s: Invalid IOCTL command.\n", DEVICE_NAME);
        return -ENOTTY;
    }

    if (arg > 255) {
        printk(KERN_WARNING "%s: IOCTL key value %lu out of range.\n", DEVICE_NAME, arg);
        return -EINVAL;
    }

    priv->key = (unsigned char)arg;
    printk(KERN_INFO "%s: Key set to %u for minor %u.\n", DEVICE_NAME, priv->key, MINOR(filp->f_inode->i_rdev));
    return 0;
}

static loff_t device_llseek(struct file *filp, loff_t offset, int whence)
{
    loff_t new_pos;

    switch(whence) {
        case SEEK_SET: new_pos = offset; break;
        case SEEK_CUR: new_pos = filp->f_pos + offset; break;
        case SEEK_END: new_pos = size + offset; break;
        default: return -EINVAL;
    }

    if (new_pos < 0 || new_pos > size) {
        printk(KERN_WARNING "%s: llseek to invalid position %lld.\n", DEVICE_NAME, new_pos);
        return -EINVAL;
    }

    filp->f_pos = new_pos;
    printk(KERN_INFO "%s: llseek successful. New position is %lld.\n", DEVICE_NAME, new_pos);
    return new_pos;
}

struct file_operations fops = {
        .owner          = THIS_MODULE,
        .open           = device_open,
        .release        = device_release,
        .read           = device_read,
        .write          = device_write,
        .llseek         = device_llseek,
        .unlocked_ioctl = device_ioctl,
};


int init_module(void)
{
    int i, j;
    int ret;

    if (size <= 0 || count <= 0) {
        printk(KERN_ERR "%s: Module params 'size' and 'count' must be positive.\n", DEVICE_NAME);
        return -EINVAL;
    }

    ret = register_chrdev(MAJOR_NUM, DEVICE_NAME, &fops);
    if (ret < 0) {
        printk(KERN_ERR "%s: Failed to register with major number %d. Error: %d\n", DEVICE_NAME, MAJOR_NUM, ret);
        return ret;
    }
    printk(KERN_INFO "%s: Registered correctly with major number %d\n", DEVICE_NAME, MAJOR_NUM);

    device_buffers = kmalloc(count * sizeof(char*), GFP_KERNEL);
    if (!device_buffers) {
        printk(KERN_ERR "%s: Failed to allocate memory for device pointers.\n", DEVICE_NAME);
        unregister_chrdev(MAJOR_NUM, DEVICE_NAME);
        return -ENOMEM;
    }

    for (i = 0; i < count; i++) {
        device_buffers[i] = kmalloc(size, GFP_KERNEL);
        if (!device_buffers[i]) {
            printk(KERN_ERR "%s: Failed to allocate memory for device buffer #%d.\n", DEVICE_NAME, i);
            for (j = 0; j < i; j++) kfree(device_buffers[j]);
            kfree(device_buffers);
            unregister_chrdev(MAJOR_NUM, DEVICE_NAME);
            return -ENOMEM;
        }
    }

    printk(KERN_INFO "%s: Module loaded.\n", DEVICE_NAME);
    printk(KERN_INFO "%s: Module loaded successfully. Create device files with 'mknod location c %d X'.\n",
        DEVICE_NAME, MAJOR_NUM);
    return 0;
}

void cleanup_module(void)
{
    int i;
    if (device_buffers) {
        for (i = 0; i < count; i++) {
            kfree(device_buffers[i]);
        }
        kfree(device_buffers);
    }

    unregister_chrdev(MAJOR_NUM, DEVICE_NAME);
    printk(KERN_INFO "%s: Module unloaded.\n", DEVICE_NAME);
}
