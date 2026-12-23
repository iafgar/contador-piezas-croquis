#pragma once

// Image helpers: inspect/decode from memory, crop RGBA, encode PNG to an arena
// buffer and compute thumbnail UVs. The translation unit must include the stb
// headers (main.cpp does; tests define the implementations before including
// this header).

#include "../big-dog-fw/base.h"
#include "model.h"

global_var const ErrorCode ErrorCode_Image_Decode = ErrorCode_Make(ErrorFacility_App, 20);
global_var const ErrorCode ErrorCode_Image_Encode = ErrorCode_Make(ErrorFacility_App, 21);
global_var const ErrorCode ErrorCode_Image_Invalid = ErrorCode_Make(ErrorFacility_App, 22);

typedef struct ImagePixels
{
    U8 *pixels; // RGBA8, width * height * 4 bytes
    U32 width;
    U32 height;
} ImagePixels;

function B8
Image_InfoFromMemory(const void *bytes, USize size, U32 *width, U32 *height, ErrorStatus *err)
{
    if(width) *width = 0;
    if(height) *height = 0;
    if(!bytes || size == 0 || size > 0x7FFFFFFF)
    {
        ErrorStatus_Set(err, ErrorCode_Image_Decode, "Image data is empty or too large");
        return false;
    }
    int w = 0;
    int h = 0;
    int channels = 0;
    if(!stbi_info_from_memory((const stbi_uc *)bytes, (int)size, &w, &h, &channels) || w <= 0 || h <= 0)
    {
        ErrorStatus_Set(err, ErrorCode_Image_Decode, "Could not inspect image header");
        return false;
    }
    if(width) *width = (U32)w;
    if(height) *height = (U32)h;
    return true;
}

function B8
Image_DecodeMemory(Arena *arena, const void *bytes, USize size, ImagePixels *out, ErrorStatus *err)
{
    if(out) *out = {};
    if(!arena || !out || !bytes || size == 0 || size > 0x7FFFFFFF)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Image_DecodeMemory: invalid argument");
        return false;
    }

    int w = 0;
    int h = 0;
    int channels = 0;
    stbi_uc *pixels = stbi_load_from_memory((const stbi_uc *)bytes, (int)size, &w, &h, &channels, 4);
    if(!pixels || w <= 0 || h <= 0)
    {
        ErrorStatus_Set(err, ErrorCode_Image_Decode, "Could not decode image from memory");
        if(pixels) stbi_image_free(pixels);
        return false;
    }

    USize pixel_bytes = (USize)w * (USize)h * 4;
    U8 *copy = (U8 *)Arena_Push(arena, pixel_bytes, 8);
    Platform_MemCopy(copy, pixels, pixel_bytes);
    stbi_image_free(pixels);

    out->pixels = copy;
    out->width = (U32)w;
    out->height = (U32)h;
    return true;
}

function B8
Image_CropRGBA(Arena *arena, const U8 *rgba, U32 src_w, U32 src_h, RectPx crop, ImagePixels *out, ErrorStatus *err)
{
    if(out) *out = {};
    if(!arena || !out || !rgba || src_w == 0 || src_h == 0 || src_w > (U32)S32_Max || src_h > (U32)S32_Max)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Image_CropRGBA: invalid argument");
        return false;
    }

    RectPx clamped = RectPx_Clamp(crop, (S32)src_w, (S32)src_h);
    if(RectPx_IsEmpty(clamped))
    {
        ErrorStatus_Set(err, ErrorCode_Image_Invalid, "Image crop is empty after clamping");
        return false;
    }

    USize row_bytes = (USize)clamped.w * 4;
    U8 *dst = (U8 *)Arena_Push(arena, row_bytes * (USize)clamped.h, 8);
    for(S32 row = 0; row < clamped.h; row += 1)
    {
        const U8 *src = rgba + (((USize)(clamped.y + row) * (USize)src_w) + (USize)clamped.x) * 4;
        Platform_MemCopy(dst + (USize)row * row_bytes, (void *)src, row_bytes);
    }

    out->pixels = dst;
    out->width = (U32)clamped.w;
    out->height = (U32)clamped.h;
    return true;
}

typedef struct ImagePngWriteCtx
{
    Arena *arena;
    String8Buffer buf;
    B8 failed;
} ImagePngWriteCtx;

function void
Image_PngWriteCallback(void *context, void *data, int size)
{
    ImagePngWriteCtx *ctx = (ImagePngWriteCtx *)context;
    if(!ctx || ctx->failed || size <= 0) return;
    if(!String8Buffer_PushBytes(ctx->arena, &ctx->buf, data, (USize)size))
    {
        ctx->failed = true;
    }
}

function B8
Image_EncodePNG(Arena *arena, const void *rgba, U32 width, U32 height, String8 *out_bytes, ErrorStatus *err)
{
    if(out_bytes) *out_bytes = {};
    if(!arena || !out_bytes || !rgba || width == 0 || height == 0 || width > (U32)S32_Max || height > (U32)S32_Max)
    {
        ErrorStatus_Set(err, ErrorCode_InvalidArgument, "Image_EncodePNG: invalid argument");
        return false;
    }

    ImagePngWriteCtx ctx = {};
    ctx.arena = arena;
    ctx.buf = String8Buffer_Alloc(arena, 256);
    int stride = (int)(width * 4);
    int ok = stbi_write_png_to_func(Image_PngWriteCallback, &ctx, (int)width, (int)height, 4, rgba, stride);
    if(!ok || ctx.failed || ctx.buf.len == 0)
    {
        ErrorStatus_Set(err, ErrorCode_Image_Encode, "Could not encode PNG");
        return false;
    }

    *out_bytes = String8Buffer_View(&ctx.buf);
    return true;
}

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
