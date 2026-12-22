# Libraw
This filter decodes Raw images through libraw library.

## Metadata

The EXIF fields of the file go to the page before the picture is decoded:
the output pid of `rfraw` carries a string property, `Metadata`, a JSON
object that `metadata()` of the universal tags returns (solvers
mm_solver_minimal_1.0.4 and mm_solver_1.0.11 onwards; older ones ignore the
property):

```json
{ "common": { "title": "...", "author": "...", "date": "2026-12-21T10:20:30.125+01:00",
              "orientation": 6, "make": "Bevara", "model": "Imaginaire 1",
              "width": 48, "height": 64, "contents": 1 },
  "exif":   { "ExposureTime": 0.004, "FNumber": 2.8, "PhotographicSensitivity": 400,
              "LensModel": "...", "GPSLatitude": [48, 51, 29.5], ... },
  "blobs":  [ { "name": "exif/MakerNote", "size": 125070 }, { "name": "xmp", "size": 1456 } ] }
```

- `exif` has the fields of the file as LibRaw meets them (its EXIF callback),
  read from the file rather than taken from what LibRaw keeps, under the
  names of Exif 2.32: the TIFF fields of the first IFD, the Exif IFD and the
  GPS IFD (`raw_meta.c` lists them). Rationals are numbers; one over 0,
  which EXIF uses for "unknown", is left out, or `null` in a list. Blank text
  is left out. A field met twice (previews repeat the EXIF) counts once.
- The maker notes, XMP, IPTC and ICC profile are not given: `blobs` lists
  them by name and size, as any value over 1 KB.
- `common`: title from ImageDescription, author from Artist, date from
  DateTimeOriginal with SubSecTimeOriginal and OffsetTimeOriginal when the
  file has them, orientation as in EXIF (1 to 8), make and model (else the
  names LibRaw gives the camera), width and height of the developed picture
  as shown, rotated, and `contents`, the number of raw pictures in the file.

Checked against Pillow 10.4.0 (its TIFF/EXIF parser, which shares nothing
with LibRaw) on the fourteen RAW files of `test_signals` - Canon CR2 and DNG,
Nikon NEF, Sony ARW, Pentax PEF, Panasonic RW2, Leica DNG and RAW,
Hasselblad 3FR - and on `RAW/meta_gps.dng`, written by
`test_signals/tools/gen_raw_metadata_sample.py` with a position, a lens, a
time zone and text in UTF-8: the same fields and values. The width and
height are those of the decoded pictures of `test-player/libraw.js`.

## Contents, and choosing one

The contents of a file are its picture - pictures, for the few cameras that take several at once -, then the previews the camera put in it, 8 at most. The list comes from LibRaw, less the previews that are not in the file. A preview is given as it is stored, not turned: `orientation` tells how to, as in EXIF. One in JPEG (`"format": "jpeg"`) leaves as it is for a JPEG decoder, `libjpeg_1` for instance, which the page names in `with`; those without compression are decoded here, LibRaw developing the 16-bit linear ones of some Canon cameras.

Checked on eight cameras and `RAW/previews.dng` against the previews found by a TIFF reader written for it and decoded by Pillow: the same bytes for those without compression, but for the 16-bit one, and at most 5 % of the pixels off by more than 8 levels in the JPEG ones, whose colours the two decoders interpolate apart. LibRaw's codes for JPEG XL previews are listed, and not decoded.

The filter tells it to the page in the member `contents` of the JSON text it sets as `Metadata` (`meta_json.h`): `contents()` of the universal tags returns it as a list, and `item="3"` or `select(3)` chooses. Items are counted from 1. The argument of the filter is `item`; without it, or with 0, the output is what it always was. One that the file does not have gives no picture, and `"item": 0` in the text. It takes the full solver 1.0.14 and the universal tags 1.0.13, or later ones.

## Requirements

[CMake](https://cmake.org/) is used as a build system. To install it, follow
[Debian build instructions](developing_in_debian.md).

[Emscripten SDK](https://emscripten.org/) is required for building
WebAssembly artifacts. To install it, follow the
[Download and Install](https://emscripten.org/docs/getting_started/downloads.html)
guide:

```bash
cd $OPT

# Get the emsdk repo.
git clone https://github.com/emscripten-core/emsdk.git

# Enter that directory.
cd emsdk

# Download and install the latest SDK tools.
./emsdk install latest

# Make the "latest" SDK "active" for the current user. (writes ~/.emscripten file)
./emsdk activate latest
```

## Building the accessor

```bash
# Setup EMSDK and other environment variables. In practice EMSDK is set to be
# $OPT/emsdk.
source $OPT/emsdk/emsdk_env.sh

# Assuming you are in the root level of the cloned repo :
emcmake cmake .
emmake make
```

Once built, you can use and distribute theora_1.wasm with your universal tags.

## Documentation

For more details, please visit our documentation at https://bevara.com/documentation/develop/.
