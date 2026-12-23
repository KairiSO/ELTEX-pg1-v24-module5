#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/slab.h>

#define BUFFER_SIZE 128

MODULE_LICENSE("GPL");
MODULE_AUTHOR("KairiSO");
MODULE_DESCRIPTION("module for contact between userspace using proc. kernel: 7.0.0-48-generic");

static int len, temp;
static char *msg;

ssize_t read_proc(struct file *filp, char *buf, size_t count, loff_t *offp)
{
    if (count > temp)
    {
        count = temp;
    }
    temp = temp - count;
    copy_to_user(buf, msg, count);
    if (count == 0)
        temp = len;
    return count;
}

ssize_t write_proc(struct file *filp, const char *buf, size_t count, loff_t *offp)
{
    copy_from_user(msg, buf, count);
    len = count;
    temp = len;
    return count;
}

static const struct proc_ops proc_fops = {
    .proc_read = read_proc,
    .proc_write = write_proc,
};

void create_new_proc_entry(void)
{
    proc_create("my_proc", 0666, NULL, &proc_fops);

    msg = kmalloc(BUFFER_SIZE * sizeof(char), GFP_KERNEL);
}

int proc_init(void)
{
    create_new_proc_entry();
    return 0;
}

void proc_cleanup(void)
{
    remove_proc_entry("my_proc", NULL);
    kfree(msg);
}

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Student");
module_init(proc_init);
module_exit(proc_cleanup);