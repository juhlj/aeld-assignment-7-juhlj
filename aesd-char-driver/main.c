/**
 * @file aesdchar.c
 * @brief Functions and data related to the AESD char driver implementation
 *
 * Based on the implementation of the "scull" device driver, found in
 * Linux Device Drivers example code.
 *
 * @author Dan Walkes
 * @date 2019-10-22
 * @copyright Copyright (c) 2019
 *
 */

#include <linux/module.h>
#include <linux/init.h>
#include <linux/printk.h>
#include <linux/types.h>
#include <linux/cdev.h>
#include <linux/fs.h> // file_operations
#include <linux/string.h>
#include "aesd-circular-buffer.h"
#include "aesdchar.h"
#include "asm-generic/errno-base.h"
#include "asm-generic/errno.h"
#include "asm/string.h"
#include "asm/uaccess.h"
#include "linux/err.h"
#include "linux/gfp_types.h"
#include "linux/mutex.h"
#include "linux/slab.h"
int aesd_major =   0; // use dynamic major
int aesd_minor =   0;
struct aesd_dev dev_aesd;
MODULE_AUTHOR("juhlj"); /** TODO: fill in your name **/
MODULE_LICENSE("Dual BSD/GPL");



int aesd_open(struct inode *inode, struct file *filp)
{
    int ret;
    PDEBUG("open");
    struct aesd_dev *dev = container_of(inode->i_cdev, struct aesd_dev, cdev);
    	if (!dev) {
		ret = -ENODEV;
		goto out;
	}
    filp->private_data = dev;
    
    return 0;
    out:
    return ret;
    	
}

int aesd_release(struct inode *inode, struct file *filp)
{
   PDEBUG("release");
    /**
     * TODO: handle release
     */
    return 0;
}

ssize_t aesd_read(struct file *filp, char __user *buf, size_t count,
                loff_t *f_pos)
{
    ssize_t retval = 0;
    PDEBUG("read %zu bytes with offset %lld",count,*f_pos);
    struct aesd_dev *dev = filp->private_data;
    struct aesd_buffer_entry *entry = aesd_circular_buffer_find_entry_offset_for_fpos(&dev->circular_buff, count, (ssize_t *)f_pos);

    /**
     * TODO: handle read
     */
    return retval;
}
bool contains_newline(void *p, ssize_t count) {
	if (memchr(p, 0x0a, count)) {
		return true;	
	}
	return false;

}
ssize_t aesd_write(struct file *filp, const char __user *buf, size_t count,
                loff_t *f_pos)
{
    char *p, *carry = NULL;
    struct aesd_circular_buffer *circ_buf;
    struct aesd_dev *dev;
    long len, cpy_len;
    uint8_t index;
    ssize_t retval = -ENOMEM;
	
    dev = filp->private_data;

	    if (count >= KMALLOC_MAX_SIZE) {
		return -ENOMEM;
	    }
	    if (!count && !buf) {
		return -EINVAL;
	    } 
    circ_buf = &dev->circular_buff;
    circ_buf->in_offs < AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED ? (index = circ_buf->in_offs) : (circ_buf->out_offs = index) ;
    p = circ_buf->entry[index].buffptr;
	    if (!p) {
		if (!(p = kzalloc(count, GFP_KERNEL))) {
			return -ENOMEM;	
		}
	    }
    len = strnlen(p, count);
    if (len < 0) {
	retval = len;
	goto out;	
    }
    if (len > 0) {
	carry = kzalloc(count + len, GFP_KERNEL);
		if (!carry) {
			retval = -ENOMEM;
			goto out;
		}
	memcpy(carry, p, len);	
	kfree(p);
	cpy_len = strncpy_from_user(carry + len, buf, count);
		if (cpy_len < 0) {
			kfree(carry);
			return cpy_len;
		}
		if (cpy_len) {
			retval = 0;
			goto out_carry;
		}
	circ_buf->entry[index].buffptr = carry;
	circ_buf->entry[index].size = cpy_len + count;
	if (contains_newline(carry, cpy_len + len)) {
		index++;

	}
	circ_buf->in_offs < AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED ? (circ_buf->in_offs = index) : (circ_buf->out_offs = index) ;
    }
    cpy_len = strncpy_from_user(p, buf, count);
    	if (cpy_len < 0) {
		retval = cpy_len;
		goto out;
	}
	if (!cpy_len) {
		retval = 0;
		goto out;
	}	
    circ_buf->entry[index].buffptr = p;
    circ_buf->entry[index].size = cpy_len;
    circ_buf->in_offs = index++;
    return cpy_len;

out_carry:
	kfree(carry);
 	return retval;
out:
    kfree(p);
    return retval;

}
struct file_operations aesd_fops = {
    .owner =    THIS_MODULE,
    .read =     aesd_read,
    .write =    aesd_write,
    .open =     aesd_open,
    .release =  aesd_release,
};

static int aesd_setup_cdev(struct aesd_dev *dev)
{
    int err, devno = MKDEV(aesd_major, aesd_minor);

    cdev_init(&dev->cdev, &aesd_fops);
    dev->cdev.owner = THIS_MODULE;
    dev->cdev.ops = &aesd_fops;
    err = cdev_add (&dev->cdev, devno, 1);
    if (err) {
        printk(KERN_ERR "Error %d adding aesd cdev", err);
    }
    return err;
}



int aesd_init_module(void)
{

    dev_t dev = 0;
    int result;

    result = alloc_chrdev_region(&dev, aesd_minor, 1,
            "aesdchar");
    aesd_major = MAJOR(dev);
    if (result < 0) {
        printk(KERN_WARNING "Can't get major %d\n", aesd_major);
        goto out;
    }
    mutex_init(&dev_aesd.lock);
    /**
     * TODO: initialize the AESD specific portion of the device
     */

    result = aesd_setup_cdev(&dev_aesd);

    if( result ) {
        unregister_chrdev_region(dev, 1);
	goto out;
    }
    return result;
	out:
	unregister_chrdev_region(dev, 1);
	return result;
}

void aesd_cleanup_module(void)
{
    dev_t devno = MKDEV(aesd_major, aesd_minor);

    cdev_del(&dev_aesd.cdev);
    mutex_destroy(&dev_aesd.lock);
    /**
     * TODO: cleanup AESD specific poritions here as necessary
     */

    unregister_chrdev_region(devno, 1);
}



module_init(aesd_init_module);
module_exit(aesd_cleanup_module);
