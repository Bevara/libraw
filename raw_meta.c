/*
 *  The EXIF fields of a camera RAW file as JSON - see raw_meta.h.
 *
 *  LibRaw keeps a dozen values of the EXIF, already converted and sometimes
 *  corrected from the maker notes. The fields given here are the ones of the
 *  file: LibRaw calls back for each tag it meets, and the values are read
 *  there, under the names and in the units of Exif 2.32 (JEITA CP-3451).
 *  Rational values are given as numbers; one with a null denominator, which
 *  is how EXIF writes "unknown" or "infinity", is left out, or null within an
 *  array. Blank text is left out too, which is how EXIF writes "unknown".
 *
 *  Copyright (c) 2026 Bevara Technologies, LLC, LGPL-3.0-or-later.
 */

#include "raw_meta.h"

int raw_stream_read(void *stream, void *buf, size_t size);

#define MAX_VALUE 1024   /* bytes of a field given in full; "blobs" beyond */
#define GPS 0x50000      /* how LibRaw marks the tags of the GPS IFD */

/* what the type of a field does not say */
enum
{
	PLAIN,
	VERSION,   /* four characters, in an UNDEFINED field */
	COMMENT,   /* text preceded by its character code */
	BLOB       /* only its size is given */
};

static const struct
{
	unsigned int tag;
	const char *name;
	int kind;
} tags[] = {
	/* TIFF fields, first IFD */
	{0x010E, "ImageDescription", PLAIN}, {0x010F, "Make", PLAIN}, {0x0110, "Model", PLAIN},
	{0x0112, "Orientation", PLAIN}, {0x011A, "XResolution", PLAIN}, {0x011B, "YResolution", PLAIN},
	{0x0128, "ResolutionUnit", PLAIN}, {0x0131, "Software", PLAIN}, {0x0132, "DateTime", PLAIN},
	{0x013B, "Artist", PLAIN}, {0x8298, "Copyright", PLAIN},
	/* Exif IFD */
	{0x829A, "ExposureTime", PLAIN}, {0x829D, "FNumber", PLAIN}, {0x8822, "ExposureProgram", PLAIN},
	{0x8824, "SpectralSensitivity", PLAIN}, {0x8827, "PhotographicSensitivity", PLAIN},
	{0x8830, "SensitivityType", PLAIN}, {0x8831, "StandardOutputSensitivity", PLAIN},
	{0x8832, "RecommendedExposureIndex", PLAIN}, {0x8833, "ISOSpeed", PLAIN},
	{0x9000, "ExifVersion", VERSION}, {0x9003, "DateTimeOriginal", PLAIN}, {0x9004, "DateTimeDigitized", PLAIN},
	{0x9010, "OffsetTime", PLAIN}, {0x9011, "OffsetTimeOriginal", PLAIN}, {0x9012, "OffsetTimeDigitized", PLAIN},
	{0x9101, "ComponentsConfiguration", PLAIN}, {0x9102, "CompressedBitsPerPixel", PLAIN},
	{0x9201, "ShutterSpeedValue", PLAIN}, {0x9202, "ApertureValue", PLAIN}, {0x9203, "BrightnessValue", PLAIN},
	{0x9204, "ExposureBiasValue", PLAIN}, {0x9205, "MaxApertureValue", PLAIN}, {0x9206, "SubjectDistance", PLAIN},
	{0x9207, "MeteringMode", PLAIN}, {0x9208, "LightSource", PLAIN}, {0x9209, "Flash", PLAIN},
	{0x920A, "FocalLength", PLAIN}, {0x9214, "SubjectArea", PLAIN}, {0x9286, "UserComment", COMMENT},
	{0x9290, "SubSecTime", PLAIN}, {0x9291, "SubSecTimeOriginal", PLAIN}, {0x9292, "SubSecTimeDigitized", PLAIN},
	{0x9400, "Temperature", PLAIN}, {0x9401, "Humidity", PLAIN}, {0x9402, "Pressure", PLAIN},
	{0x9403, "WaterDepth", PLAIN}, {0x9404, "Acceleration", PLAIN}, {0x9405, "CameraElevationAngle", PLAIN},
	{0xA000, "FlashpixVersion", VERSION}, {0xA001, "ColorSpace", PLAIN},
	{0xA002, "PixelXDimension", PLAIN}, {0xA003, "PixelYDimension", PLAIN},
	{0xA20B, "FlashEnergy", PLAIN}, {0xA20E, "FocalPlaneXResolution", PLAIN}, {0xA20F, "FocalPlaneYResolution", PLAIN},
	{0xA210, "FocalPlaneResolutionUnit", PLAIN}, {0xA214, "SubjectLocation", PLAIN}, {0xA215, "ExposureIndex", PLAIN},
	{0xA217, "SensingMethod", PLAIN}, {0xA300, "FileSource", PLAIN}, {0xA301, "SceneType", PLAIN},
	{0xA302, "CFAPattern", PLAIN}, {0xA401, "CustomRendered", PLAIN}, {0xA402, "ExposureMode", PLAIN},
	{0xA403, "WhiteBalance", PLAIN}, {0xA404, "DigitalZoomRatio", PLAIN}, {0xA405, "FocalLengthIn35mmFilm", PLAIN},
	{0xA406, "SceneCaptureType", PLAIN}, {0xA407, "GainControl", PLAIN}, {0xA408, "Contrast", PLAIN},
	{0xA409, "Saturation", PLAIN}, {0xA40A, "Sharpness", PLAIN}, {0xA40C, "SubjectDistanceRange", PLAIN},
	{0xA420, "ImageUniqueID", PLAIN}, {0xA430, "CameraOwnerName", PLAIN}, {0xA431, "BodySerialNumber", PLAIN},
	{0xA432, "LensSpecification", PLAIN}, {0xA433, "LensMake", PLAIN}, {0xA434, "LensModel", PLAIN},
	{0xA435, "LensSerialNumber", PLAIN}, {0xA500, "Gamma", PLAIN},
	{0x927C, "exif/MakerNote", BLOB},
	/* GPS IFD */
	{GPS | 0x00, "GPSVersionID", PLAIN}, {GPS | 0x01, "GPSLatitudeRef", PLAIN}, {GPS | 0x02, "GPSLatitude", PLAIN},
	{GPS | 0x03, "GPSLongitudeRef", PLAIN}, {GPS | 0x04, "GPSLongitude", PLAIN}, {GPS | 0x05, "GPSAltitudeRef", PLAIN},
	{GPS | 0x06, "GPSAltitude", PLAIN}, {GPS | 0x07, "GPSTimeStamp", PLAIN}, {GPS | 0x08, "GPSSatellites", PLAIN},
	{GPS | 0x09, "GPSStatus", PLAIN}, {GPS | 0x0A, "GPSMeasureMode", PLAIN}, {GPS | 0x0B, "GPSDOP", PLAIN},
	{GPS | 0x0C, "GPSSpeedRef", PLAIN}, {GPS | 0x0D, "GPSSpeed", PLAIN}, {GPS | 0x0E, "GPSTrackRef", PLAIN},
	{GPS | 0x0F, "GPSTrack", PLAIN}, {GPS | 0x10, "GPSImgDirectionRef", PLAIN}, {GPS | 0x11, "GPSImgDirection", PLAIN},
	{GPS | 0x12, "GPSMapDatum", PLAIN}, {GPS | 0x1B, "GPSProcessingMethod", COMMENT},
	{GPS | 0x1C, "GPSAreaInformation", COMMENT}, {GPS | 0x1D, "GPSDateStamp", PLAIN},
	{GPS | 0x1E, "GPSDifferential", PLAIN}, {GPS | 0x1F, "GPSHPositioningError", PLAIN},
	/* what other standards put in a TIFF, first IFD */
	{0x02BC, "xmp", BLOB}, {0x83BB, "iptc", BLOB}, {0x8773, "icc", BLOB},
};

#define TAG_COUNT (sizeof(tags) / sizeof(tags[0]))
_Static_assert(TAG_COUNT <= sizeof(((RawMeta *)0)->seen), "RawMeta.seen is too short");

static unsigned int get16(const unsigned char *p, int big)
{
	return big ? (unsigned int)p[0] << 8 | p[1] : (unsigned int)p[1] << 8 | p[0];
}

static unsigned int get32(const unsigned char *p, int big)
{
	return big ? get16(p, 1) << 16 | get16(p + 2, 1) : get16(p + 2, 0) << 16 | get16(p, 0);
}

/* bytes per value of each TIFF type; 0 for one that is not known */
static unsigned int type_size(int type)
{
	static const unsigned char sizes[] = {0, 1, 1, 2, 4, 8, 1, 1, 2, 4, 8, 4, 8, 4};
	if (type == 129)   /* UTF-8 text, Exif 3.0 */
		return 1;
	return type > 0 && type < (int)sizeof(sizes) ? sizes[type] : 0;
}

/* 0 for a value that is not a number: a rational over 0, NaN, infinity */
static int number(const unsigned char *p, int type, int big, double *out)
{
	double n, d;
	switch (type)
	{
	case 1: case 7: *out = p[0]; return 1;
	case 3: *out = get16(p, big); return 1;
	case 4: case 13: *out = get32(p, big); return 1;
	case 6: *out = (signed char)p[0]; return 1;
	case 8: *out = (short)get16(p, big); return 1;
	case 9: *out = (int)get32(p, big); return 1;
	case 5: case 10:
		n = type == 5 ? (double)get32(p, big) : (double)(int)get32(p, big);
		d = type == 5 ? (double)get32(p + 4, big) : (double)(int)get32(p + 4, big);
		if (d == 0)
			return 0;
		*out = n / d;
		return 1;
	case 11:
	{
		unsigned int v = get32(p, big);
		float f;
		memcpy(&f, &v, 4);
		*out = f;
		return isfinite(*out);
	}
	case 12:
	{
		unsigned long long v = (unsigned long long)get32(big ? p : p + 4, big) << 32 | get32(big ? p + 4 : p, big);
		memcpy(out, &v, 8);
		return isfinite(*out);
	}
	default: return 0;
	}
}

/* EXIF text is ASCII; cameras write UTF-8 or ISO 8859-1 into it too. */
static int put_text(JSONText *j, const char *name, const unsigned char *v, size_t len, char *copy, size_t cap)
{
	size_t n = 0;
	while (n < len && v[n])
		n++;
	while (n && v[n - 1] == ' ')
		n--;
	if (!n)
		return 0;
	json_key(j, name);
	json_string(j, (const char *)v, n, !json_is_utf8(v, n));
	if (copy)
		snprintf(copy, cap, "%.*s", (int)n, (const char *)v);
	return 1;
}

static int put_comment(JSONText *j, const char *name, const unsigned char *v, size_t len, int big)
{
	size_t i;
	int blank = 1;
	if (len <= 8)
		return 0;
	if (!memcmp(v, "UNICODE", 8))
	{
		for (i = 8; i + 1 < len && get16(v + i, big); i += 2)
			if (get16(v + i, big) != ' ')
				blank = 0;
		if (blank)
			return 0;
		json_key(j, name);
		json_put(j, "\"");
		for (i = 8; i + 1 < len && get16(v + i, big); i += 2)
		{
			char unit[8];   /* a JSON escape is a UTF-16 unit too */
			snprintf(unit, sizeof(unit), "\\u%04X", get16(v + i, big));
			json_put(j, unit);
		}
		json_put(j, "\"");
		return 1;
	}
	if (!memcmp(v, "JIS\0\0\0\0", 8))
		return 0;
	return put_text(j, name, v + 8, len - 8, NULL, 0);
}

static void put_values(JSONText *j, const char *name, const unsigned char *v, int type, unsigned int count, int big)
{
	unsigned int i, size = type_size(type);
	double d;
	if (count == 1)
	{
		if (!number(v, type, big, &d))
			return;
		json_key(j, name);
		json_number(j, d);
		return;
	}
	for (i = 0; i < count && !number(v + i * size, type, big, &d); i++)
		;
	if (i == count)
		return;
	json_key(j, name);
	json_put(j, "[");
	for (i = 0; i < count; i++)
	{
		json_comma(j);
		if (number(v + i * size, type, big, &d))
			json_number(j, d);
		else
			json_put(j, "null");
	}
	json_put(j, "]");
}

/* LibRaw calls this for every tag, its stream placed on the value; "len" is a
 * number of values. The tags of the n-th TIFF IFD come as (n << 20 | tag),
 * those of the first IFD of a Panasonic file as (0x30000 | tag), those of the
 * Exif IFD as they are. The other IFDs describe previews. */
static void on_tag(void *context, int id, int type, int len, unsigned int order, void *stream, INT64 base)
{
	RawMeta *m = (RawMeta *)context;
	unsigned char v[MAX_VALUE];
	unsigned int tag = (unsigned int)id, size = type_size(type), i;
	int big = order == 0x4D4D;
	char *copy = NULL;
	size_t cap = 0, bytes;
	double d;

	if (tag >> 20 == 1 || tag >> 16 == 3)
		tag &= 0xFFFF;
	for (i = 0; i < TAG_COUNT && tags[i].tag != tag; i++)
		;
	/* the previews of a file repeat its EXIF: the first one counts */
	if (i == TAG_COUNT || m->seen[i] || !size || len <= 0)
		return;
	bytes = (size_t)len * size;
	if (tags[i].kind == BLOB || bytes > MAX_VALUE)
	{
		char name[64];
		m->seen[i] = 1;
		snprintf(name, sizeof(name), "%s%s", tags[i].kind == BLOB ? "" : "exif/", tags[i].name);
		json_blob(&m->blobs, name, bytes);
		return;
	}
	if (raw_stream_read(stream, v, bytes) != (int)bytes)
		return;
	m->seen[i] = 1;

	switch (tag)
	{
	case 0x010E: copy = m->title; cap = sizeof(m->title); break;
	case 0x010F: copy = m->make; cap = sizeof(m->make); break;
	case 0x0110: copy = m->model; cap = sizeof(m->model); break;
	case 0x013B: copy = m->author; cap = sizeof(m->author); break;
	case 0x9003: copy = m->date; cap = sizeof(m->date); break;
	case 0x9011: copy = m->zone; cap = sizeof(m->zone); break;
	case 0x9291: copy = m->subsec; cap = sizeof(m->subsec); break;
	case 0x0112:
		if (number(v, type, big, &d) && d >= 1 && d <= 8)
			m->orientation = (int)d;
		break;
	default: break;
	}
	if (type == 2 || type == 129 || tags[i].kind == VERSION)
		put_text(&m->exif, tags[i].name, v, bytes, copy, cap);
	else if (tags[i].kind == COMMENT)
		put_comment(&m->exif, tags[i].name, v, bytes, big);
	else
		put_values(&m->exif, tags[i].name, v, type, (unsigned int)len, big);
}

void raw_meta_listen(libraw_data_t *raw, RawMeta *m)
{
	memset(m, 0, sizeof(*m));
	libraw_set_exifparser_handler(raw, on_tag, m);
}

static void put_common_text(JSONText *j, const char *name, const char *text)
{
	put_text(j, name, (const unsigned char *)text, strlen(text), NULL, 0);
}

/* "YYYY:MM:DD HH:MM:SS" as ISO 8601, with the fraction of a second and the
 * offset if the file gives them. An unknown date is written with zeros or
 * spaces in place of its digits. */
static void put_date(JSONText *j, const RawMeta *m)
{
	static const char model[] = "dddd:dd:dd dd:dd:dd";
	const char *s = m->date;
	char out[80];
	size_t i, n;
	if (strlen(s) != sizeof(model) - 1 || !strncmp(s, "0000", 4))
		return;
	for (i = 0; model[i]; i++)
		if (model[i] == 'd' ? s[i] < '0' || s[i] > '9' : s[i] != model[i])
			return;
	n = (size_t)snprintf(out, sizeof(out), "%.4s-%.2s-%.2sT%.8s", s, s + 5, s + 8, s + 11);
	if (m->subsec[0] && json_only(m->subsec, "0123456789"))
		n += (size_t)snprintf(out + n, sizeof(out) - n, ".%s", m->subsec);
	if (strlen(m->zone) == 6 && (m->zone[0] == '+' || m->zone[0] == '-') && m->zone[3] == ':' && json_only(m->zone + 1, "0123456789:"))
		snprintf(out + n, sizeof(out) - n, "%s", m->zone);
	json_key(j, "date");
	json_string(j, out, strlen(out), 0);
}

void raw_check_previews(libraw_data_t *raw, const unsigned char *data, size_t size)
{
	libraw_thumbnail_list_t *list = &raw->thumbs_list;
	int i, kept = 0;
	for (i = 0; i < list->thumbcount && i < LIBRAW_THUMBNAIL_MAXCOUNT; i++)
	{
		libraw_thumbnail_item_t t = list->thumblist[i];
		const unsigned long long bitmap = 3ULL * t.twidth * t.theight;
		if (t.toffset <= 0 || (unsigned long long)t.toffset + 4 > size || t.tformat == LIBRAW_INTERNAL_THUMBNAIL_DNG_YCBCR)
			continue;
		/* the first byte of a JPEG is wrong in some Canon files, as LibRaw knows */
		if (t.tformat == LIBRAW_INTERNAL_THUMBNAIL_JPEG && (data[t.toffset + 1] != 0xD8 || data[t.toffset + 2] != 0xFF))
		{
			/* the small RGB picture of a CR2, which its tags say is JPEG */
			if (!bitmap || t.tlength != bitmap)
				continue;
			t.tformat = LIBRAW_INTERNAL_THUMBNAIL_PPM;
		}
		list->thumblist[kept++] = t;
	}
	list->thumbcount = kept;
}

unsigned int raw_pictures(const libraw_data_t *raw)
{
	return raw->idata.raw_count ? raw->idata.raw_count : 1;
}

unsigned int raw_contents(const libraw_data_t *raw)
{
	const int previews = raw->thumbs_list.thumbcount;
	return raw_pictures(raw) + (previews > 0 ? (unsigned int)previews : 0);
}

int raw_jpeg_size(const unsigned char *data, size_t size, unsigned int *width, unsigned int *height)
{
	size_t at = 2;
	if (size < 4 || data[1] != 0xD8)
		return 0;
	while (at + 9 <= size && data[at] == 0xFF)
	{
		const unsigned int marker = data[at + 1];
		if (marker == 0xFF)   /* fill byte */
		{
			at++;
			continue;
		}
		/* the frame headers, SOF0 to SOF15, but for DHT, JPG and DAC */
		if (marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC)
		{
			*height = get16(data + at + 5, 1);
			*width = get16(data + at + 7, 1);
			return *width && *height;
		}
		at += 2 + get16(data + at + 2, 1);
	}
	return 0;
}

/* The size of a preview, as it is stored. */
static void preview_size(const libraw_thumbnail_item_t *t, const unsigned char *data, size_t size, unsigned int *width, unsigned int *height)
{
	*width = t->twidth;
	*height = t->theight;
	/* LibRaw takes the size of a JPEG from tags that may be missing */
	if (t->tformat == LIBRAW_INTERNAL_THUMBNAIL_JPEG && t->toffset > 0 && (unsigned long long)t->toffset < size)
		raw_jpeg_size(data + t->toffset, size - (size_t)t->toffset, width, height);
}

static void put_size(JSONText *j, unsigned int width, unsigned int height)
{
	if (!width || !height)
		return;
	json_key(j, "width");
	json_number(j, width);
	json_key(j, "height");
	json_number(j, height);
}

/* "contents", see json_contents(). A preview that another module has to decode
 * tells its format. It is given as it is stored, and tells how to turn it. */
static void put_contents(JSONText *j, const libraw_data_t *raw, unsigned int item, const unsigned char *data, size_t size)
{
	const unsigned int pictures = raw_pictures(raw), count = raw_contents(raw);
	unsigned int i;

	json_contents(j, "image", count, item, 1);
	json_key(j, "list");
	json_put(j, "[");
	for (i = 0; i < count; i++)
	{
		json_comma(j);
		json_put(j, "{");
		if (i < pictures)
			put_size(j, raw->sizes.iwidth, raw->sizes.iheight);
		else
		{
			const libraw_thumbnail_item_t *t = &raw->thumbs_list.thumblist[i - pictures];
			const char *format = t->tformat == LIBRAW_INTERNAL_THUMBNAIL_JPEG ? "jpeg" : t->tformat == LIBRAW_INTERNAL_THUMBNAIL_JPEGXL ? "jpegxl" : NULL;
			/* LibRaw's codes for a half turn and the two quarter turns */
			const int orientation = t->tflip == 3 ? 3 : t->tflip == 5 ? 8 : t->tflip == 6 ? 6 : 1;
			unsigned int width, height;
			json_key(j, "kind");
			json_string(j, "preview", 7, 0);
			preview_size(t, data, size, &width, &height);
			put_size(j, width, height);
			if (format)
			{
				json_key(j, "format");
				json_string(j, format, strlen(format), 0);
			}
			if (orientation != 1)
			{
				json_key(j, "orientation");
				json_number(j, orientation);
			}
		}
		json_put(j, "}");
	}
	json_put(j, "]}");
}

char *raw_metadata(libraw_data_t *raw, RawMeta *m, unsigned int item, const unsigned char *data, size_t size)
{
	const unsigned int pictures = raw_pictures(raw);
	JSONText all;
	unsigned int i;
	int has_xmp = 0, has_icc = 0;

	for (i = 0; i < TAG_COUNT; i++)
	{
		has_xmp |= tags[i].tag == 0x02BC && m->seen[i];
		has_icc |= tags[i].tag == 0x8773 && m->seen[i];
	}
	/* those that are not in the TIFF structure, as in a CR3 */
	if (!has_xmp && raw->idata.xmplen)
		json_blob(&m->blobs, "xmp", raw->idata.xmplen);
	if (!has_icc && raw->color.profile_length)
		json_blob(&m->blobs, "icc", raw->color.profile_length);

	memset(&all, 0, sizeof(all));
	json_put(&all, "{\"common\":{");
	put_common_text(&all, "title", m->title);
	put_common_text(&all, "author", m->author);
	put_date(&all, m);
	if (m->orientation)
	{
		json_key(&all, "orientation");
		json_number(&all, m->orientation);
	}
	/* a file without these two tags names its camera another way, which
	 * LibRaw knows */
	put_common_text(&all, "make", m->make[0] ? m->make : raw->idata.make);
	put_common_text(&all, "model", m->model[0] ? m->model : raw->idata.model);
	/* the developed picture, upright, or the preview, as it is stored */
	if (libraw_adjust_sizes_info_only(raw) != LIBRAW_SUCCESS)
		raw->sizes.iwidth = raw->sizes.iheight = 0;
	if (item > pictures && item <= raw_contents(raw))
	{
		unsigned int width, height;
		preview_size(&raw->thumbs_list.thumblist[item - 1 - pictures], data, size, &width, &height);
		put_size(&all, width, height);
	}
	else if (item)
		put_size(&all, raw->sizes.iwidth, raw->sizes.iheight);
	if (raw->idata.raw_count)
	{
		json_key(&all, "contents");
		json_number(&all, raw->idata.raw_count);
	}
	json_put(&all, "}");
	if (m->exif.len)
	{
		json_put(&all, ",\"exif\":{");
		json_bytes(&all, m->exif.text, m->exif.len);
		json_put(&all, "}");
	}
	if (m->blobs.len)
	{
		json_put(&all, ",\"blobs\":[");
		json_bytes(&all, m->blobs.text, m->blobs.len);
		json_put(&all, "]");
	}
	put_contents(&all, raw, item, data, size);
	json_put(&all, "}");
	if (m->exif.failed || m->blobs.failed || all.failed)
		json_free(&all);
	raw_meta_free(m);
	return all.text;
}

void raw_meta_free(RawMeta *m)
{
	json_free(&m->exif);
	json_free(&m->blobs);
}
