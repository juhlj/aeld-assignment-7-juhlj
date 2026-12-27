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
#include "linux/stddef.h"
#include "linux/uaccess.h"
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

   struct aesd_dev *dev = (struct aesd_dev *)filp->private_data;
   struct aesd_circular_buffer *circ_buf = &dev->circular_buff;
    /**
     * TODO: handle release
     */
    return 0;
}

ssize_t aesd_read(struct file *filp, char __user *buf, size_t count,
                loff_t *f_pos)
{
    void *fill, *entry;
    ssize_t do_copy, copy_left, retval = 0;
    off_t pos = 0;
    uint8_t index;

    PDEBUG("read %zu bytes with offset %lld",count,*f_pos);

    struct aesd_dev *dev = filp->private_data;
    struct aesd_circular_buffer *circ_buf = &dev->circular_buff;
    if (*f_pos >= circ_buf->size) {
	return 0;
    }
   index = circ_buf->out_offs;
    fill = kzalloc(count, GFP_KERNEL);
    	if (!fill) { 
		return -ENOMEM;
	} 

	copy_left = count;
	mutex_lock(&dev->lock);
	
	while (copy_left && index < AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED) 
	{
		copy_left < circ_buf->entry[index].size ? do_copy = (circ_buf->entry[index].size - copy_left) : (do_copy = circ_buf->entry[index].size) ;

		entry = circ_buf->entry[index].buffptr;

			if (!entry || !do_copy) {
				break;
			}

		memcpy(fill + pos, entry, do_copy);

		pos += do_copy;
		copy_left -= do_copy;
		(circ_buf->entry[index].size - do_copy) == 0 ? index++ : index;
	}
	circ_buf->out_offs ? index = 0 : index ;
	while (circ_buf->out_offs && index < circ_buf->out_offs) {

			copy_left < circ_buf->entry[index].size ? do_copy = (circ_buf->entry[index].size - copy_left) : (do_copy = circ_buf->entry[index].size) ;		
			entry = circ_buf->entry[index].buffptr;
				if (!entry || !do_copy) {
					break;
				}
			memcpy(fill + pos, entry, do_copy);
			pos += do_copy;
			copy_left -= do_copy;
			(circ_buf->entry[index].size - do_copy) == 0 ? index++ : index;
		
	}
    	if (copy_to_user(buf, fill, count)) {
		goto out;
		retval = -EFAULT;
	}
	*f_pos += pos;
	mutex_unlock(&dev->lock);
    /**
     * TODO: handle read
     */
out:
    kfree(fill);
    return pos;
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

    struct aesd_buffer_entry *entry;
    size_t entry_rtn;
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
    mutex_lock(&dev->lock);
    circ_buf = &dev->circular_buff;
    circ_buf->in_offs < AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED ? (entry = &circ_buf->entry[circ_buf->in_offs]) : (entry = &circ_buf->entry[circ_buf->out_offs]) ;
	
	
	if (contains_newline(entry->buffptr, entry->size)) {
		circ_buf->size -= entry->size;
		entry->size = 0;
		kfree(entry->buffptr);
		entry->buffptr = NULL;
	}
	if (!(entry->buffptr)) {
		if (!(entry->buffptr = kzalloc(count, GFP_KERNEL))) { 
			return -ENOMEM;	
		};
	}
    len = strnlen(entry->buffptr, entry->size);
    if (len < 0) {
	retval = len;
	goto out;	
    }
    if (len) {
	if (!(entry->buffptr = krealloc(entry->buffptr, count + len, GFP_KERNEL))) {
		return -ENOMEM;
	}
    }
    cpy_len = strncpy_from_user(entry->buffptr + len, buf, count);
    	if (cpy_len < 0) {
		retval = cpy_len;
		goto out;
	}
	if (!cpy_len) {
		retval = 0;
		goto out;
	}	
    entry->size += cpy_len;
    *f_pos += cpy_len;
    if (contains_newline((void *)entry->buffptr, len + cpy_len)) {
    	aesd_circular_buffer_add_entry(circ_buf, entry);
    }

    mutex_unlock(&dev->lock);
    return cpy_len;

out:
    
    kfree(entry->buffptr);

    entry->buffptr = NULL;
    entry->size = 0;
    mutex_unlock(&dev->lock);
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
