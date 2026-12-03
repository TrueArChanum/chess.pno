
// pzaudio_blob.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include <stdint.h>
#include <stdbool.h>

#include "RAM_map.h"
#include "kprintf.h"
#include "pzaudio_lz4.h"
#include "pzaudio_blob.h"

#define AUDIO_CHUNK_SIZE        1048576u
#define AUDIO_MAX_CHUNKS ((AUDIO_BLOB_SIZE + AUDIO_CHUNK_SIZE - 1u) / AUDIO_CHUNK_SIZE)

#define AUDIO_FOOTER_SIZE       32u
#define AUDIO_INDEX_ENTRY_SIZE  12u

#define AUDIO_FLAG_COMPRESSED   0u
#define AUDIO_FLAG_RAW          1u

typedef struct
{
    uint32_t compressed_size;
    uint32_t original_size;
    uint32_t flags;

} AudioChunkEntry;

static uint32_t read_u32le(const uint8_t *p)
{
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

static void copy_bytes(uint8_t *dst, const uint8_t *src, uint32_t size)
{
    uint32_t i;

    for (i = 0; i < size; i++)
        dst[i] = src[i];
}

bool pzaudio_blob_load(uint32_t loaded_size)
{
    uint8_t *base;
    const uint8_t *footer;
    AudioChunkEntry entries[AUDIO_MAX_CHUNKS];
    uint8_t chunk_buffer[AUDIO_CHUNK_SIZE];     // NOTE: we have 8 MiB Stack, its fine!

    uint32_t version;
    uint32_t original_size;
    uint32_t payload_size;
    uint32_t chunk_count;
    uint32_t chunk_size;
    uint32_t index_offset;
    uint32_t index_end;
    uint32_t i;
    uint32_t src_end;
    uint32_t dst_end;

    base = (uint8_t *)(uintptr_t)RAM_AUDIO_BASE;

    if (loaded_size < AUDIO_FOOTER_SIZE)
    {
        kprintf("_blob_load ERROR 00 !\n");
        return false;
    }

    if (loaded_size > RAM_AUDIO_MAX_SIZE)
    {
        kprintf("_blob_load ERROR 01 !\n");
        return false;
    }

    footer = base + loaded_size - AUDIO_FOOTER_SIZE;

    if (footer[0] != 'P' ||
        footer[1] != 'Z' ||
        footer[2] != 'C' ||
        footer[3] != 'H' ||
        footer[4] != 'N' ||
        footer[5] != 'K' ||
        footer[6] != '1' ||
        footer[7] != 0)
    {
        kprintf("_blob_load ERROR 02 !\n");
        return false;
    }

    version = read_u32le(footer + 8);
    original_size = read_u32le(footer + 12);
    payload_size = read_u32le(footer + 16);
    chunk_count = read_u32le(footer + 20);
    chunk_size = read_u32le(footer + 24);
    index_offset = read_u32le(footer + 28);

    if (version != 1u)
    {
        kprintf("_blob_load ERROR 03 !\n");
        return false;
    }

    if (original_size != AUDIO_BLOB_SIZE)
    {
        kprintf("_blob_load ERROR 04 !\n");
        return false;
    }

    if (original_size > RAM_AUDIO_MAX_SIZE)
    {
        kprintf("_blob_load ERROR 05 !\n");
        return false;
    }

    if (chunk_size != AUDIO_CHUNK_SIZE)
    {
        kprintf("_blob_load ERROR 06 !\n");
        return false;
    }

    if (chunk_count == 0u || chunk_count > AUDIO_MAX_CHUNKS)
    {
        kprintf("_blob_load ERROR 07 !\n");
        return false;
    }

    if (index_offset != payload_size)
    {
        kprintf("_blob_load ERROR 08 !\n");
        return false;
    }

    if (payload_size > loaded_size - AUDIO_FOOTER_SIZE)
    {
        kprintf("_blob_load ERROR 09 !\n");
        return false;
    }

    if (chunk_count > (~0u / AUDIO_INDEX_ENTRY_SIZE))
    {
        kprintf("_blob_load ERROR 0A !\n");
        return false;
    }

    index_end = index_offset +
                chunk_count * AUDIO_INDEX_ENTRY_SIZE;

    if (index_end < index_offset)
    {
        kprintf("_blob_load ERROR 0B !\n");
        return false;
    }

    if (index_end > loaded_size - AUDIO_FOOTER_SIZE)
    {
        kprintf("_blob_load ERROR 0C !\n");
        return false;
    }

    for (i = 0; i < chunk_count; i++)
    {
        const uint8_t *entry;
        uint32_t expected_size;

        entry = base + index_offset + i * AUDIO_INDEX_ENTRY_SIZE;

        entries[i].compressed_size = read_u32le(entry);
        entries[i].original_size = read_u32le(entry + 4);
        entries[i].flags = read_u32le(entry + 8);

        if (i + 1u < chunk_count)
            expected_size = AUDIO_CHUNK_SIZE;
        else
            expected_size = original_size - i * AUDIO_CHUNK_SIZE;

        if (entries[i].original_size != expected_size)
        {
            kprintf("_blob_load ERROR 0D !\n");
            return false;
        }

        if (entries[i].compressed_size == 0u)
        {
            kprintf("_blob_load ERROR 0E !\n");
            return false;
        }

        if (entries[i].compressed_size > entries[i].original_size)
        {
            kprintf("_blob_load ERROR 0F !\n");
            return false;
        }

        if (entries[i].flags == AUDIO_FLAG_RAW)
        {
            if (entries[i].compressed_size != entries[i].original_size)
            {
                kprintf("_blob_load ERROR 10 !\n");
                return false;
            }
        }
        else if (entries[i].flags == AUDIO_FLAG_COMPRESSED)
        {
            if (entries[i].compressed_size >= entries[i].original_size)
            {
                kprintf("_blob_load ERROR 11 !\n");
                return false;
            }
        }
        else
        {
            kprintf("_blob_load ERROR 12 !\n");
            return false;
        }
    }

    src_end = payload_size;
    dst_end = original_size;

    for (i = chunk_count; i != 0u; i--)
    {
        const AudioChunkEntry *entry;
        uint32_t src_start;
        uint32_t dst_start;
        uint32_t decoded_size;
        const uint8_t *src;

        entry = &entries[i - 1u];

        if (entry->compressed_size > src_end)
        {
            kprintf("_blob_load ERROR 13 !\n");
            return false;
        }

        if (entry->original_size > dst_end)
        {
            kprintf("_blob_load ERROR 14 !\n");
            return false;
        }

        src_start = src_end - entry->compressed_size;
        dst_start = dst_end - entry->original_size;

        if (src_start > payload_size)
        {
            kprintf("_blob_load ERROR 15 !\n");
            return false;
        }

        if (entry->compressed_size > payload_size - src_start)
        {
            kprintf("_blob_load ERROR 16 !\n");
            return false;
        }

        if (dst_start < src_start)
        {
            kprintf("_blob_load ERROR 17 !\n");
            return false;
        }

        src = base + src_start;

        if (entry->flags == AUDIO_FLAG_RAW)
        {
            copy_bytes(chunk_buffer, src, entry->original_size);
            decoded_size = entry->original_size;
        }
        else
        {
            decoded_size = pzaudio_lz4_decompress(src, entry->compressed_size, chunk_buffer, entry->original_size);

            if (decoded_size != entry->original_size)
            {
                kprintf("_blob_load ERROR 18 !\n");
                return false;
            }
        }

        copy_bytes(base + dst_start, chunk_buffer, decoded_size);

        src_end = src_start;
        dst_end = dst_start;
    }

    if (src_end != 0u || dst_end != 0u)
    {
        kprintf("_blob_load ERROR 19 !\n");
        return false;
    }

    if (base[0] != 'P' ||
        base[1] != 'Z' ||
        base[2] != 'A' ||
        base[3] != 'U' ||
        base[4] != 'D' ||
        base[5] != 'I' ||
        base[6] != 'O' ||
        base[7] != 0)
    {
        kprintf("_blob_load ERROR 1A !\n");
        return false;
    }

    return true;
}
