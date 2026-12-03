
// pzaudio_lz4.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#ifndef PZAUDIO_LZ4_H
#define PZAUDIO_LZ4_H

#ifndef PZAUDIO_LZ4_SIZE_TYPE
#define PZAUDIO_LZ4_SIZE_TYPE unsigned int
#endif

PZAUDIO_LZ4_SIZE_TYPE pzaudio_lz4_decompress(
    const unsigned char *src,
    PZAUDIO_LZ4_SIZE_TYPE src_size,
    unsigned char *dst,
    PZAUDIO_LZ4_SIZE_TYPE dst_capacity
);

#endif

