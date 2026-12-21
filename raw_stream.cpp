/*
 *  The one C++ call raw_meta.c needs: LibRaw hands its EXIF callback the
 *  stream it is reading as an object, not as a function. A virtual call, so
 *  no symbol of LibRaw or of the C++ runtime is referenced here.
 */

#include "libraw/libraw_datastream.h"

extern "C" int raw_stream_read(void *stream, void *buf, size_t size)
{
	return ((LibRaw_abstract_datastream *)stream)->read(buf, 1, size);
}
