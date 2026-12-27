/**
 * @file aesd-circular-buffer.c
 * @brief Functions and data related to a circular buffer imlementation
 *
 * @author Dan Walkes
 * @date 2020-03-01
 * @copyright Copyright (c) 2020
 *
 */

#ifdef __KERNEL__
#include <linux/string.h>
#include <linux/slab.h>
#else
#include <stdlib.h>
#include <string.h>
#endif

#include "aesd-circular-buffer.h"

/**
 * @param buffer the buffer to search for corresponding offset.  Any necessary locking must be performed by caller.
 * @param char_offset the position to search for in the buffer list, describing the zero referenced
 *      character index if all buffer strings were concatenated end to end
 * @param entry_offset_byte_rtn is a pointer specifying a location to store the byte of the returned aesd_buffer_entry
 *      buffptr member corresponding to char_offset.  This value is only set when a matching char_offset is found
 *      in aesd_buffer.
 * @return the struct aesd_buffer_entry structure representing the position described by char_offset, or
 * NULL if this position is not available in the buffer (not enough data is written).
 */
struct aesd_buffer_entry *aesd_circular_buffer_find_entry_offset_for_fpos(struct aesd_circular_buffer *buffer,
            size_t char_offset, size_t *entry_offset_byte_rtn )
{
	bool handling_out = false;
	size_t offset;
	uint8_t index = buffer->out_offs;
	uint8_t units = buffer->in_offs;
	offset = 0;
	#ifdef __KERNEL__
	if (char_offset == buffer->size) {
		if (buffer->in_offs < AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED) {
			return &buffer->entry[buffer->in_offs];
		} else {
			if (buffer->entry[buffer->out_offs].buffptr) {
				buffer->size -= buffer->entry[buffer->out_offs].size;
				kfree(buffer->entry[buffer->out_offs].buffptr);
			}
			memset(&buffer->entry[buffer->out_offs], 0 ,sizeof(struct aesd_buffer_entry));
			return 	&buffer->entry[buffer->out_offs];	
		}
		return buffer->in_offs < AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED ? &buffer->entry[buffer->in_offs] : &buffer->entry[buffer->out_offs] ;
	}
	#endif
		while (offset < char_offset) {
			offset += buffer->entry[index].size;	

			if (index + 1 < units) {
				index++;
			} else {
				if (buffer->full && !handling_out) {
					index = 0;
					units = buffer->out_offs;
					handling_out = true;
				}
			}
		}
	if ((char_offset - offset) > 0) {
		*entry_offset_byte_rtn = (char_offset - (offset - buffer->entry[index].size));

	}
	if (*entry_offset_byte_rtn > buffer->entry[index].size) {
		return NULL;
	}

	if (index < buffer->in_offs) {
		return &buffer->entry[index];
	}
	return NULL;
    /**
    * TODO: implement per description
    */

}
/**
* Adds entry @param add_entry to @param buffer in the location specified in buffer->in_offs.
* If the buffer was already full, overwrites the oldest entry and advances buffer->out_offs to the
* new start location.
* Any necessary locking must be handled by the caller
* Any memory referenced in @param add_entry must be allocated by and/or must have a lifetime managed by the caller.
*/
void aesd_circular_buffer_add_entry(struct aesd_circular_buffer *buffer, const struct aesd_buffer_entry *add_entry)
{	


	struct aesd_buffer_entry ent;
		if (buffer->in_offs == AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED) {
			ent = buffer->entry[buffer->out_offs];
		/*	#ifdef __KERNEL__
			buffer->size += add_entry->size;
			if (buffer->entry[buffer->out_offs].buffptr) {
				kfree(buffer->entry[buffer->out_offs].buffptr);
				buffer->size -= buffer->entry[buffer->out_offs].size;
				buffer->entry[buffer->out_offs].buffptr = NULL;
				buffer->entry[buffer->out_offs].size = 0;
			}
			#endif */
			buffer->full = true;
			buffer->entry[buffer->out_offs++] = *add_entry;
			return;
		}
		#ifdef __KERNEL__
		memcpy(&buffer->entry[buffer->in_offs++], add_entry, sizeof(struct aesd_buffer_entry));
		buffer->size += add_entry->size;
		#else
		buffer->entry[buffer->in_offs++] = *add_entry;
		#endif
    /**
     *
    * TODO: implement per description
    */

	}


/**
* Initializes the circular buffer described by @param buffer to an empty struct
*/
void aesd_circular_buffer_init(struct aesd_circular_buffer *buffer)
{
    memset(buffer,0,sizeof(struct aesd_circular_buffer));
}
