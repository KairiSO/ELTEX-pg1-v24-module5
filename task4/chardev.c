#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/uaccess.h>

#define SUCCESS 0
#define DEVICE_NAME "chardev" /* Dev name as it appears in /proc/devices */
#define BUF_LEN 80            /* Max length of the message */

MODULE_LICENSE("GPL");
MODULE_AUTHOR("KairiSO");
MODULE_DESCRIPTION("Character device exchanging data with userspace");

static int major;                                   /* major number assigned to our device driver */
static atomic_t already_open = ATOMIC_INIT(0);      /* prevent double open */
static char msg[BUF_LEN] = "Hello from chardev!\n"; /* returned by read */
static struct class *cls;

/* How much of the buffer is occupied by the current message (+ '\0'). */
static size_t chardev_used_memory(void)
{
    return strlen(msg) + 1;
}

static int device_open(struct inode *inode, struct file *file)
{
    if (atomic_cmpxchg(&already_open, 0, 1))
        return -EBUSY;

    try_module_get(THIS_MODULE);
    return SUCCESS;
}

static int device_release(struct inode *inode, struct file *file)
{
    atomic_set(&already_open, 0);
    module_put(THIS_MODULE);
    return SUCCESS;
}

/* Return msg to userspace, starting from *offset. */
static ssize_t device_read(struct file *filp, char __user *buffer,
                           size_t length, loff_t *offset)
{
    size_t msg_len = strlen(msg);
    size_t bytes_read;

    if (*offset >= msg_len)
    {
        *offset = 0; /* end of message, next read starts over */
        return 0;
    }

    bytes_read = min(length, msg_len - (size_t)*offset);
    if (copy_to_user(buffer, msg + *offset, bytes_read))
        return -EFAULT;

    *offset += bytes_read;
    return bytes_read;
}

static ssize_t device_write(struct file *filp, const char __user *buff,
                            size_t len, loff_t *off)
{
    size_t n = min(len, (size_t)(BUF_LEN - 1));

    if (copy_from_user(msg, buff, n))
        return -EFAULT;
    msg[n] = '\0';
    while (n > 0 && (msg[n - 1] == '\n' || msg[n - 1] == '\r'))
        msg[--n] = '\0';

    pr_info("chardev: used memory: %zu of %d bytes\n",
            chardev_used_memory(), BUF_LEN);

    return len;
}

static struct file_operations chardev_fops = {
    .read = device_read,
    .write = device_write,
    .open = device_open,
    .release = device_release,
};

static int __init chardev_init(void)
{
    major = register_chrdev(0, DEVICE_NAME, &chardev_fops);
    if (major < 0)
    {
        pr_alert("Registering char device failed with %d\n", major);
        return major;
    }
    pr_info("I was assigned major number %d.\n", major);

    /* Since Linux 6.4 class_create() takes only the name */
    cls = class_create(DEVICE_NAME);
    if (IS_ERR(cls))
    {
        unregister_chrdev(major, DEVICE_NAME);
        return PTR_ERR(cls);
    }

    if (IS_ERR(device_create(cls, NULL, MKDEV(major, 0), NULL, DEVICE_NAME)))
    {
        class_destroy(cls);
        unregister_chrdev(major, DEVICE_NAME);
        return -ENODEV;
    }

    pr_info("Device created on /dev/%s\n", DEVICE_NAME);
    return SUCCESS;
}

static void __exit chardev_exit(void)
{
    device_destroy(cls, MKDEV(major, 0));
    class_destroy(cls);
    unregister_chrdev(major, DEVICE_NAME);
}

module_init(chardev_init);
module_exit(chardev_exit);