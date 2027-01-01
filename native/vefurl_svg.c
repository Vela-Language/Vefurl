/* Vefurl SVG icon rasterizer (nanosvg, zlib license). */
#include <stdlib.h>
#include <string.h>

#define NANOSVG_IMPLEMENTATION
#include "nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvgrast.h"

/* Rasterize an SVG string into a width x height RGBA (non-premultiplied)
 * buffer allocated with malloc. Returns 1 on success. */
int vef_svg_rasterize(const char *svg_text, int width, int height, unsigned char **out_pixels)
{
    if (!svg_text || !out_pixels || width <= 0 || height <= 0 || width > 1024 || height > 1024)
        return 0;
    *out_pixels = NULL;
    NSVGimage *image = nsvgParse((char *)svg_text, "px", 96.0f);
    if (!image)
        return 0;
    NSVGrasterizer *rast = nsvgCreateRasterizer();
    if (!rast) {
        nsvgDelete(image);
        return 0;
    }
    unsigned char *pixels = (unsigned char *)calloc((size_t)width * (size_t)height * 4, 1);
    if (!pixels) {
        nsvgDeleteRasterizer(rast);
        nsvgDelete(image);
        return 0;
    }
    float iw = image->width > 0.0f ? image->width : 24.0f;
    float ih = image->height > 0.0f ? image->height : 24.0f;
    float sx = (float)width / iw;
    float sy = (float)height / ih;
    float scale = sx < sy ? sx : sy;
    float tx = ((float)width - iw * scale) * 0.5f;
    float ty = ((float)height - ih * scale) * 0.5f;
    nsvgRasterize(rast, image, tx, ty, scale, pixels, width, height, width * 4);
    nsvgDeleteRasterizer(rast);
    nsvgDelete(image);
    *out_pixels = pixels;
    return 1;
}
