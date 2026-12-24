/*
 * kbleds.c - мигание LED CapsLock/NumLock, управление через sysfs.
 *
 * Основано на классическом примере kbleds.c (ioctl KDSETLED на активной
 * консоли) и sysfs.c. Значение, записанное в /sys/kernel/kbleds/mask:
 *   0 - мигание выключено (LED возвращаются в обычный режим);
 *   1 - мигает CapsLock;
 *   2 - мигает NumLock;
 *   3 - мигают оба.
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/tty.h>			/* fg_console, MAX_NR_CONSOLES */
#include <linux/kd.h>			/* KDSETLED */
#include <linux/vt.h>
#include <linux/console_struct.h>	/* vc_cons */
#include <linux/vt_kern.h>
#include <linux/timer.h>
#include <linux/jiffies.h>

#define BLINK_DELAY	(HZ / 5)
#define NUML_LED	0x02	/* LED_NUM в KDSETLED (uapi/linux/kd.h) */
#define CAPS_LED	0x04	/* LED_CAP в KDSETLED (uapi/linux/kd.h) */
#define RESTORE_LEDS	0xFF
#define MAX_MASK	3

static struct timer_list my_timer;
static struct tty_driver *my_driver;
static struct kobject *kbleds_kobj;

static unsigned int mask;
static bool led_on;

static void kbleds_setled(int value)
{
	if (my_driver && vc_cons[fg_console].d)
		(my_driver->ops->ioctl)(vc_cons[fg_console].d->port.tty,
					KDSETLED, value);
}

/* Переводит пользовательскую маску в маску KDSETLED:
 * бит 0 (1) - CapsLock, бит 1 (2) - NumLock. */
static int kbleds_hw_mask(unsigned int m)
{
	int hw = 0;

	if (m & 1)
		hw |= CAPS_LED;
	if (m & 2)
		hw |= NUML_LED;

	return hw;
}

static void my_timer_func(struct timer_list *ptr)
{
	led_on = !led_on;
	kbleds_setled(led_on ? kbleds_hw_mask(mask) : 0);
	mod_timer(&my_timer, jiffies + BLINK_DELAY);
}

static ssize_t mask_show(struct kobject *kobj, struct kobj_attribute *attr,
			 char *buf)
{
	return sysfs_emit(buf, "%u\n", mask);
}

static ssize_t mask_store(struct kobject *kobj, struct kobj_attribute *attr,
			  const char *buf, size_t count)
{
	unsigned int val;
	int ret;

	ret = kstrtouint(buf, 0, &val);
	if (ret)
		return ret;
	if (val > MAX_MASK)
		return -EINVAL;

	mask = val;
	if (mask) {
		led_on = true;
		mod_timer(&my_timer, jiffies + BLINK_DELAY);
	} else {
		timer_delete_sync(&my_timer);
		kbleds_setled(RESTORE_LEDS);
	}

	return count;
}

static struct kobj_attribute mask_attribute =
	__ATTR(mask, 0660, mask_show, mask_store);

static int __init kbleds_init(void)
{
	int error;

	pr_info("kbleds: loading\n");
	my_driver = vc_cons[fg_console].d->port.tty->driver;
	timer_setup(&my_timer, my_timer_func, 0);

	kbleds_kobj = kobject_create_and_add("kbleds", kernel_kobj);
	if (!kbleds_kobj)
		return -ENOMEM;

	error = sysfs_create_file(kbleds_kobj, &mask_attribute.attr);
	if (error)
		kobject_put(kbleds_kobj);

	return error;
}

static void __exit kbleds_cleanup(void)
{
	pr_info("kbleds: unloading...\n");
	timer_delete_sync(&my_timer);
	kbleds_setled(RESTORE_LEDS);
	kobject_put(kbleds_kobj);
}

module_init(kbleds_init);
module_exit(kbleds_cleanup);

MODULE_DESCRIPTION("Blink CapsLock/NumLock LEDs, controlled through sysfs");
MODULE_LICENSE("GPL");