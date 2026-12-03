
// pzaudio_lz4.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "pzaudio_lz4.h"

static int pzaudio_lz4_read_length(const unsigned char **src, const unsigned char *src_end, PZAUDIO_LZ4_SIZE_TYPE *length)
{
    unsigned int value;

    for (;;)
    {
        if (*src >= src_end)    return 0;

        value = *(*src)++;

        if (*length > (PZAUDIO_LZ4_SIZE_TYPE)~0u - value)   return 0;

        *length += value;

        if (value != 255u)
            return 1;
    }
}

PZAUDIO_LZ4_SIZE_TYPE pzaudio_lz4_decompress(
    const unsigned char *src,
    PZAUDIO_LZ4_SIZE_TYPE src_size,
    unsigned char *dst,
    PZAUDIO_LZ4_SIZE_TYPE dst_capacity
)
{
    const unsigned char *ip;
    const unsigned char *iend;
    unsigned char *op;
    unsigned char *oend;

    if (src == 0 || dst == 0 || src_size == 0u || dst_capacity == 0u)   return 0u;

    ip = src;
    iend = src + src_size;
    op = dst;
    oend = dst + dst_capacity;

    while (ip < iend)
    {
        unsigned int token;
        PZAUDIO_LZ4_SIZE_TYPE literal_length;
        PZAUDIO_LZ4_SIZE_TYPE match_length;
        unsigned int offset;
        unsigned char *match;

        token = *ip++;

        literal_length = (PZAUDIO_LZ4_SIZE_TYPE)(token >> 4);

        if (literal_length == 15u)
        {
            if (!pzaudio_lz4_read_length(&ip, iend, &literal_length))   return 0u;
        }
        if (literal_length > (PZAUDIO_LZ4_SIZE_TYPE)(iend - ip))        return 0u;
        if (literal_length > (PZAUDIO_LZ4_SIZE_TYPE)(oend - op))        return 0u;

        while (literal_length != 0u)
        {
            *op++ = *ip++;
            literal_length--;
        }

        if (ip == iend)
            return (PZAUDIO_LZ4_SIZE_TYPE)(op - dst);

        if ((PZAUDIO_LZ4_SIZE_TYPE)(iend - ip) < 2u)                    return 0u;

        offset = (unsigned int)ip[0] | ((unsigned int)ip[1] << 8);

        ip += 2;

        if (offset == 0u)                                               return 0u;
        if ((PZAUDIO_LZ4_SIZE_TYPE)(op - dst) < offset)                 return 0u;

        match_length = (PZAUDIO_LZ4_SIZE_TYPE)(token & 15u);

        if (match_length == 15u)
        {
            if (!pzaudio_lz4_read_length(&ip, iend, &match_length))     return 0u;
        }

        if (match_length > (PZAUDIO_LZ4_SIZE_TYPE)~0u - 4u)             return 0u;

        match_length += 4u;

        if (match_length > (PZAUDIO_LZ4_SIZE_TYPE)(oend - op))          return 0u;

        match = op - offset;

        while (match_length != 0u)
        {
            *op++ = *match++;
            match_length--;
        }
    }

    return 0u;
}

