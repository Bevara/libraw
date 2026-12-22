/*
 *  The EXIF fields of a camera RAW file as JSON, for the page (see
 *  meta_json.h). Independent of GPAC: it builds natively too.
 *
 *  Copyright (c) 2026 Bevara Technologies, LLC, LGPL-3.0-or-later.
 */

#ifndef _RAW_META_H_
#define _RAW_META_H_

#include "libraw/libraw.h"
#include "meta_json.h"

typedef struct
{
	JSONText exif, blobs;
	unsigned char seen[128];   /* by rank in the table of tags */
	char title[256], author[128], make[128], model[128], date[32], subsec[16], zone[16];
	int orientation;
} RawMeta;

/* To be called before libraw_open_buffer(), which then fills meta. */
void raw_meta_listen(libraw_data_t *raw, RawMeta *meta);

/* Once the file is open: a JSON text to free(), or NULL without memory. It
 * computes the size of the developed picture in raw->sizes, so nothing else
 * is to be asked of raw afterwards. Releases meta. item: the content the file
 * is read for, from 1, or 0 for one it does not have; data, size: the file. */
char *raw_metadata(libraw_data_t *raw, RawMeta *meta, unsigned int item, const unsigned char *data, size_t size);

/* LibRaw lists the previews from the tags alone. To be called once the file is
 * open and before what follows, which count on it: leaves out of the list
 * those that are not in the file, and corrects one that says JPEG and is not. */
void raw_check_previews(libraw_data_t *raw, const unsigned char *data, size_t size);

/* What a file holds, counted from 1: its pictures - one, but for the few
 * cameras that take several at once - then the previews its camera made, in
 * the order LibRaw finds them. */
unsigned int raw_pictures(const libraw_data_t *raw);
unsigned int raw_contents(const libraw_data_t *raw);

/* The size of a JPEG stream, from its frame header. 0 if it has none. */
int raw_jpeg_size(const unsigned char *data, size_t size, unsigned int *width, unsigned int *height);

/* Releases meta when raw_metadata() is not called. */
void raw_meta_free(RawMeta *meta);

#endif
