#pragma once

// Domain-specific image helpers: thumbnail UV for a piece inside a sketch crop.
// Generic decode/crop/PNG helpers live in big-dog-fw/image.h.

#include "../big-dog-fw/image.h"
#include "model.h"

function Rng2F32
Image_ThumbUV(const Asset *asset, RectPx crop, PiezaBBox bbox)
{
    Rng2F32 uv = {};
    if(!asset || asset->width == 0 || asset->height == 0) return uv;

    RectPx c = RectPx_Clamp(crop, (S32)asset->width, (S32)asset->height);
    if(RectPx_IsEmpty(c)) return uv;

    F32 left = 0.0f;
    F32 top = 0.0f;
    F32 right = (F32)c.w;
    F32 bottom = (F32)c.h;
    if(bbox.valid)
    {
        left = bbox.min_x;
        top = bbox.min_y;
        right = bbox.max_x;
        bottom = bbox.max_y;
    }

    F32 pad = Max(8.0f, (F32)MinS32(c.w, c.h) * 0.08f);
    left = Clamp(0.0f, left - pad, (F32)c.w);
    top = Clamp(0.0f, top - pad, (F32)c.h);
    right = Clamp(0.0f, right + pad, (F32)c.w);
    bottom = Clamp(0.0f, bottom + pad, (F32)c.h);
    if(right < left) right = left;
    if(bottom < top) bottom = top;

    F32 u0 = ((F32)c.x + left) / (F32)asset->width;
    F32 v0 = ((F32)c.y + top) / (F32)asset->height;
    F32 u1 = ((F32)c.x + right) / (F32)asset->width;
    F32 v1 = ((F32)c.y + bottom) / (F32)asset->height;
    uv.p0 = V2(Clamp(0.0f, u0, 1.0f), Clamp(0.0f, v0, 1.0f));
    uv.p1 = V2(Clamp(0.0f, u1, 1.0f), Clamp(0.0f, v1, 1.0f));
    return uv;
}
