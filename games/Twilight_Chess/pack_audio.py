#!/usr/bin/env python3

# pack_audio.py

# TODO convert stuff beforehand: ffmpeg -i menu_open.wav -ar 48000 -ac 2 -c:a pcm_s16le menu_open.normalized.wav

# python3 pack_audio.py Assets -o twilight_chess.audio

# or explicitly:

# python3 pack_audio.py \
#     Assets/menu_open.normalized.wav \
#     Assets/hit.normalized.wav \
#     Assets/crit.normalized.wav \
#     Assets/footsteps.normalized.wav \
#     Assets/victory_2.normalized.wav \
#     Assets/defeat_2.normalized.wav \
#     Assets/beautiful_forest.normalized.wav \
#     Assets/night_of_the_streets.normalized.wav \
#     Assets/true_love.normalized.wav \
#     -o twilight_chess.audio


#!/usr/bin/env python3

import argparse
import os
import struct
import sys
import wave


MAGIC = b"PZAUDIO\x00"
VERSION = 1

MAX_NAME_LENGTH = 64

SAMPLE_RATE = 48000
CHANNELS = 2
BITS_PER_SAMPLE = 16

BYTES_PER_SAMPLE = BITS_PER_SAMPLE // 8
BYTES_PER_FRAME = CHANNELS * BYTES_PER_SAMPLE


HEADER_STRUCT = struct.Struct("<8sIII")
ENTRY_STRUCT = struct.Struct("<64sIII")


HEADER_SIZE = HEADER_STRUCT.size
ENTRY_SIZE = ENTRY_STRUCT.size


def fail(message):
    print("error:", message, file=sys.stderr)
    sys.exit(1)


def read_wav(path):
    try:
        with wave.open(path, "rb") as wav:
            channels = wav.getnchannels()
            sample_width = wav.getsampwidth()
            sample_rate = wav.getframerate()
            frame_count = wav.getnframes()
            compression = wav.getcomptype()

            if channels != CHANNELS:
                fail(
                    f"{path}: expected {CHANNELS} channels, "
                    f"got {channels}"
                )

            if sample_width != BYTES_PER_SAMPLE:
                fail(
                    f"{path}: expected {BITS_PER_SAMPLE}-bit PCM, "
                    f"got {sample_width * 8}-bit"
                )

            if sample_rate != SAMPLE_RATE:
                fail(
                    f"{path}: expected {SAMPLE_RATE} Hz, "
                    f"got {sample_rate} Hz"
                )

            if compression != "NONE":
                fail(
                    f"{path}: expected uncompressed PCM, "
                    f"got {compression}"
                )

            data = wav.readframes(frame_count)

    except wave.Error as exc:
        fail(f"{path}: invalid WAV: {exc}")

    except OSError as exc:
        fail(f"{path}: {exc}")

    expected_size = frame_count * BYTES_PER_FRAME

    if len(data) != expected_size:
        fail(
            f"{path}: PCM size mismatch: "
            f"expected {expected_size} bytes, "
            f"got {len(data)}"
        )

    return data, frame_count


def asset_name_from_path(path):
    name = os.path.splitext(
        os.path.basename(path)
    )[0]

    if name.endswith(".normalized"):
        name = name[:-len(".normalized")]

    try:
        name_bytes = name.encode("ascii")
    except UnicodeEncodeError:
        fail(
            f"{path}: asset name must contain only ASCII characters"
        )

    if len(name_bytes) >= MAX_NAME_LENGTH:
        fail(
            f"{path}: asset name is too long "
            f"(maximum {MAX_NAME_LENGTH - 1} bytes)"
        )

    return name, name_bytes


def collect_inputs(paths):
    files = []

    for path in paths:
        if os.path.isdir(path):
            for filename in sorted(os.listdir(path)):
                if filename.lower().endswith(".wav"):
                    files.append(
                        os.path.join(path, filename)
                    )
        else:
            files.append(path)

    if not files:
        fail("no WAV files found")

    files = sorted(files)

    return files


def build_asset_blob(files):
    assets = []

    for path in files:
        name, name_bytes = asset_name_from_path(path)

        print(f"packing {path} -> {name}")

        for existing in assets:
            if existing["name"] == name:
                fail(
                    f"duplicate asset name: {name}"
                )

        data, frames = read_wav(path)

        assets.append(
            {
                "name": name,
                "name_bytes": name_bytes,
                "data": data,
                "frames": frames,
            }
        )

    asset_count = len(assets)

    data_offset = (
        HEADER_SIZE +
        asset_count * ENTRY_SIZE
    )

    for asset in assets:
        asset["offset"] = data_offset
        asset["size"] = len(asset["data"])

        data_offset += asset["size"]

    header = HEADER_STRUCT.pack(
        MAGIC,
        VERSION,
        asset_count,
        HEADER_SIZE
    )

    table = bytearray()

    for asset in assets:
        name_field = (
            asset["name_bytes"] +
            b"\x00" *
            (MAX_NAME_LENGTH - len(asset["name_bytes"]))
        )

        entry = ENTRY_STRUCT.pack(
            name_field,
            asset["offset"],
            asset["size"],
            asset["frames"]
        )

        table += entry

    blob = bytearray()

    blob += header
    blob += table

    for asset in assets:
        blob += asset["data"]

    return bytes(blob), assets


def write_blob(path, blob):
    try:
        with open(path, "wb") as output:
            output.write(blob)

    except OSError as exc:
        fail(
            f"cannot write {path}: {exc}"
        )


def print_summary(output_path, blob, assets):
    print()
    print(f"created: {output_path}")
    print(f"assets: {len(assets)}")
    print(f"size: {len(blob)} bytes")
    print()

    for asset in assets:
        duration = asset["frames"] / SAMPLE_RATE

        print(
            f"  {asset['name']:<24} "
            f"{asset['frames']:>8} frames  "
            f"{duration:>8.2f} sec  "
            f"{asset['size']:>10} bytes"
        )


def main():
    parser = argparse.ArgumentParser(
        description=(
            "Pack normalized 48 kHz stereo S16LE WAV files "
            "into a Twilight Chess audio blob."
        )
    )

    parser.add_argument(
        "inputs",
        nargs="+",
        help="WAV files and/or directories containing WAV files"
    )

    parser.add_argument(
        "-o",
        "--output",
        default="twilight_chess.audio",
        help=(
            "output file "
            "(default: twilight_chess.audio)"
        )
    )

    args = parser.parse_args()

    files = collect_inputs(args.inputs)

    blob, assets = build_asset_blob(files)

    write_blob(
        args.output,
        blob
    )

    print_summary(
        args.output,
        blob,
        assets
    )


if __name__ == "__main__":
    main()
