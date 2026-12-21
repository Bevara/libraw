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
 * is to be asked of raw afterwards. Releases meta. */
char *raw_metadata(libraw_data_t *raw, RawMeta *meta);

/* Releases meta when raw_metadata() is not called. */
void raw_meta_free(RawMeta *meta);

#endif
