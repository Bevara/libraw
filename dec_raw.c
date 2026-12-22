/*
 *			GPAC - Multimedia Framework C SDK
 *
 *  This file is part of GPAC / camera RAW image decoder filter
 *  based on LibRaw (https://www.libraw.org/)
 *
 */

#include <gpac/filters.h>
#include <string.h>
#include "libraw/libraw.h"
#include "raw_meta.h"

typedef struct
{
	/* the argument: the content to decode, as for rfraw */
	u32 item;

	GF_FilterPid *ipid, *opid;

	Bool is_playing;
	u32 src_timescale;
	u32 codec_id;
	u32 ofmt;
} GF_RAWDecCtx;

static GF_Err rawdec_configure_pid(GF_Filter *filter, GF_FilterPid *pid, Bool is_remove)
{
	const GF_PropertyValue *prop;
	GF_RAWDecCtx *ctx = (GF_RAWDecCtx *)gf_filter_get_udta(filter);

	if (is_remove)
	{
		if (ctx->opid)
		{
			gf_filter_pid_remove(ctx->opid);
			ctx->opid = NULL;
		}
		ctx->ipid = NULL;
		return GF_OK;
	}
	if (!gf_filter_pid_check_caps(pid))
		return GF_NOT_SUPPORTED;

	prop = gf_filter_pid_get_property(pid, GF_PROP_PID_CODECID);
	if (!prop)
		return GF_NOT_SUPPORTED;
	ctx->ipid = pid;

	if (!ctx->opid)
	{
		ctx->opid = gf_filter_pid_new(filter);
	}

	// copy properties at init or reconfig
	gf_filter_pid_copy_properties(ctx->opid, ctx->ipid);
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_CODECID, &PROP_UINT(GF_CODECID_RAW));

	// actual pixel format/size are set once the image has been decoded,
	// since only LibRaw knows the final layout after demosaicing
	if (!ctx->ofmt)
	{
		ctx->ofmt = GF_PIXEL_RGB;
		gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_PIXFMT, &PROP_UINT(GF_PIXEL_RGB));
	}

	return GF_OK;
}

/* A preview that is not compressed, as 8-bit RGB: the output has no path to
 * the page for grey pictures. NULL if it is not one. */
static u8 *rawdec_preview(libraw_data_t *raw, int rank, u32 *width, u32 *height)
{
	int errc = 0;
	size_t i, n;
	u8 *rgb = NULL;
	libraw_processed_image_t *img;

	errc = libraw_unpack_thumb_ex(raw, rank);
	if (errc != LIBRAW_SUCCESS)
	{
		GF_LOG(GF_LOG_ERROR, GF_LOG_CODEC, ("[RAW] no preview %d: %s\n", rank + 1, libraw_strerror(errc)));
		return NULL;
	}
	img = libraw_dcraw_make_mem_thumb(raw, &errc);
	if (img && img->type == LIBRAW_IMAGE_BITMAP && (img->colors == 1 || img->colors == 3) && (img->bits == 8 || img->bits == 16))
	{
		n = (size_t)img->width * img->height;
		if (n && img->data_size >= n * img->colors * (img->bits / 8))
			rgb = (u8 *)malloc(n * 3);
		for (i = 0; rgb && i < n * 3; i++)
		{
			const size_t from = img->colors == 1 ? i / 3 : i;
			rgb[i] = img->bits == 8 ? img->data[from] : (u8)(((const u16 *)img->data)[from] >> 8);
		}
		*width = img->width;
		*height = img->height;
	}
	if (!rgb)
		GF_LOG(GF_LOG_ERROR, GF_LOG_CODEC, ("[RAW] preview %d is in a format this filter does not decode\n", rank + 1));
	if (img)
		libraw_dcraw_clear_mem(img);
	return rgb;
}

static GF_Err rawdec_process(GF_Filter *filter)
{
	GF_FilterPacket *pck, *dst_pck;
	u8 *data, *output;
	u32 size;
	int ret, errc;
	libraw_data_t *raw;
	libraw_processed_image_t *img;
	GF_RAWDecCtx *ctx = (GF_RAWDecCtx *)gf_filter_get_udta(filter);

	pck = gf_filter_pid_get_packet(ctx->ipid);
	if (!pck)
	{
		if (gf_filter_pid_is_eos(ctx->ipid))
		{
			gf_filter_pid_set_eos(ctx->opid);
			return GF_EOS;
		}
		return GF_OK;
	}
	data = (u8 *)gf_filter_pck_get_data(pck, &size);

	if (!data)
	{
		gf_filter_pid_drop_packet(ctx->ipid);
		return GF_IO_ERR;
	}

	raw = libraw_init(0);
	if (!raw)
	{
		gf_filter_pid_drop_packet(ctx->ipid);
		return GF_OUT_OF_MEM;
	}

	/* one of the pictures of a file that has several; LibRaw takes its last
	 * one for a number too high, which the previews have */
	if (ctx->item > 1)
		raw->rawparams.shot_select = ctx->item - 1;
	ret = libraw_open_buffer(raw, data, size);
	if (ret != LIBRAW_SUCCESS)
	{
		GF_LOG(GF_LOG_ERROR, GF_LOG_CODEC, ("[RAW] libraw_open_buffer failed: %s\n", libraw_strerror(ret)));
		libraw_close(raw);
		gf_filter_pid_drop_packet(ctx->ipid);
		return GF_NON_COMPLIANT_BITSTREAM;
	}

	raw_check_previews(raw, data, size);
	if (ctx->item > raw_pictures(raw))
	{
		u32 width = 0, height = 0;
		u8 *rgb = rawdec_preview(raw, (int)(ctx->item - 1 - raw_pictures(raw)), &width, &height);
		libraw_close(raw);
		if (!rgb)
		{
			gf_filter_pid_drop_packet(ctx->ipid);
			return GF_NOT_SUPPORTED;
		}
		gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_PIXFMT, &PROP_UINT(GF_PIXEL_RGB));
		gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_WIDTH, &PROP_UINT(width));
		gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_HEIGHT, &PROP_UINT(height));
		dst_pck = gf_filter_pck_new_alloc(ctx->opid, width * height * 3, &output);
		if (dst_pck)
		{
			memcpy(output, rgb, (size_t)width * height * 3);
			gf_filter_pck_merge_properties(pck, dst_pck);
			gf_filter_pck_set_dependency_flags(dst_pck, 0);
			gf_filter_pck_send(dst_pck);
		}
		free(rgb);
		gf_filter_pid_drop_packet(ctx->ipid);
		return dst_pck ? GF_OK : GF_OUT_OF_MEM;
	}

	raw->params.output_bps = 8;
	raw->params.output_color = 1; /* sRGB */
	raw->params.output_tiff = 0;
	raw->params.use_camera_wb = 1;

	ret = libraw_unpack(raw);
	if (ret != LIBRAW_SUCCESS)
	{
		GF_LOG(GF_LOG_ERROR, GF_LOG_CODEC, ("[RAW] libraw_unpack failed: %s\n", libraw_strerror(ret)));
		libraw_close(raw);
		gf_filter_pid_drop_packet(ctx->ipid);
		return GF_NON_COMPLIANT_BITSTREAM;
	}

	ret = libraw_dcraw_process(raw);
	if (ret != LIBRAW_SUCCESS)
	{
		GF_LOG(GF_LOG_ERROR, GF_LOG_CODEC, ("[RAW] libraw_dcraw_process failed: %s\n", libraw_strerror(ret)));
		libraw_close(raw);
		gf_filter_pid_drop_packet(ctx->ipid);
		return GF_NON_COMPLIANT_BITSTREAM;
	}

	errc = 0;
	img = libraw_dcraw_make_mem_image(raw, &errc);
	if (!img || errc != LIBRAW_SUCCESS)
	{
		GF_LOG(GF_LOG_ERROR, GF_LOG_CODEC, ("[RAW] libraw_dcraw_make_mem_image failed: %s\n", libraw_strerror(errc)));
		if (img)
			libraw_dcraw_clear_mem(img);
		libraw_close(raw);
		gf_filter_pid_drop_packet(ctx->ipid);
		return GF_NON_COMPLIANT_BITSTREAM;
	}

	ctx->ofmt = (img->colors == 4) ? GF_PIXEL_RGBA : (img->colors == 1) ? GF_PIXEL_GREYSCALE : GF_PIXEL_RGB;
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_PIXFMT, &PROP_UINT(ctx->ofmt));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_WIDTH, &PROP_UINT(img->width));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_HEIGHT, &PROP_UINT(img->height));

	dst_pck = gf_filter_pck_new_alloc(ctx->opid, img->data_size, &output);
	if (!dst_pck)
	{
		libraw_dcraw_clear_mem(img);
		libraw_close(raw);
		gf_filter_pid_drop_packet(ctx->ipid);
		return GF_OUT_OF_MEM;
	}
	memcpy(output, img->data, img->data_size);

	gf_filter_pck_merge_properties(pck, dst_pck);
	gf_filter_pck_set_dependency_flags(dst_pck, 0);
	gf_filter_pck_send(dst_pck);

	libraw_dcraw_clear_mem(img);
	libraw_close(raw);
	gf_filter_pid_drop_packet(ctx->ipid);

	return GF_OK;
}

static const GF_FilterCapability RAWDecCaps[] =
	{
		CAP_UINT(GF_CAPS_INPUT, GF_PROP_PID_STREAM_TYPE, GF_STREAM_VISUAL),
		CAP_UINT(GF_CAPS_INPUT, GF_PROP_PID_CODECID, GF_4CC('R', 'A', 'W', 'I')),
		CAP_BOOL(GF_CAPS_INPUT_EXCLUDED, GF_PROP_PID_UNFRAMED, GF_TRUE),
		CAP_UINT(GF_CAPS_OUTPUT, GF_PROP_PID_STREAM_TYPE, GF_STREAM_VISUAL),
		CAP_UINT(GF_CAPS_OUTPUT, GF_PROP_PID_CODECID, GF_CODECID_RAW),
};

#define OFFS(_n) #_n, offsetof(GF_RAWDecCtx, _n)
static const GF_FilterArgs RAWDecArgs[] =
	{
		{OFFS(item), "the content to decode, from 1: the pictures, then the previews; 0 for the first picture", GF_PROP_UINT, "0", NULL, 0},
		{0}};

GF_FilterRegister RAWDecoderRegister = {
	.name = "rawdec",
	GF_FS_SET_DESCRIPTION("Camera RAW image decoder")
		GF_FS_SET_HELP("This filter decodes camera RAW images (CR2, NEF, ARW, DNG, ORF, RAF, RW2, ...) using LibRaw.")
			.private_size = sizeof(GF_RAWDecCtx),
	.args = RAWDecArgs,
	SETCAPS(RAWDecCaps),
	.configure_pid = rawdec_configure_pid,
	.process = rawdec_process,
};

const GF_FilterRegister * EMSCRIPTEN_KEEPALIVE rawdec_register(GF_FilterSession *session)
{
	return &RAWDecoderRegister;
}


#include "filter_register.h"
__attribute__((constructor))
void register_rawdec(void) {
    gf_filter_auto_register("rawdec", rawdec_register);
}
