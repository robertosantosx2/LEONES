"""Bounded-memory writer for the canonical ASMBIN tokenizer section.

The JSON document and vocabulary map are parsed once, but the concatenated
token-byte blob and full tokenizer-section blob are never materialized.
The 8 MiB fixed-size BPE table is built in place and emitted sequentially.
"""
from __future__ import annotations

import json
import struct
from array import array
from pathlib import Path
from typing import BinaryIO

TOK_HEADER_SIZE = 64
HT_BITS = 19
HT_SIZE = 1 << HT_BITS
HT_MASK = HT_SIZE - 1
FIB_MULT = 0x9E3779B97F4A7C15
EMPTY_RANK = 0xFFFFFFFF
MAX_HASH_PROBES = 1024
U32_MAX = (1 << 32) - 1
U64_MASK = (1 << 64) - 1


class TokenizerExportError(ValueError):
    """The source tokenizer cannot be represented by the current ASMBIN layout."""


def align64(value: int) -> int:
    if value < 0 or value > U64_MASK - 63:
        raise TokenizerExportError("tokenizer offset overflows uint64")
    return (value + 63) & ~63


def _bytes_to_unicode() -> dict[int, str]:
    byte_values = (
        list(range(ord("!"), ord("~") + 1))
        + list(range(ord("¡"), ord("¬") + 1))
        + list(range(ord("®"), ord("ÿ") + 1))
    )
    codepoints = byte_values[:]
    extra = 0
    for value in range(256):
        if value not in byte_values:
            byte_values.append(value)
            codepoints.append(256 + extra)
            extra += 1
    return dict(zip(byte_values, (chr(cp) for cp in codepoints)))


def _write_padding(stream: BinaryIO, absolute_target: int) -> None:
    current = stream.tell()
    if absolute_target < current:
        raise TokenizerExportError("internal tokenizer layout moved backwards")
    if absolute_target > current:
        stream.write(b"\x00" * (absolute_target - current))


def write_tokenizer_section(
    stream: BinaryIO,
    tokenizer_json: str | Path,
    vocab_size: int,
    *,
    max_probe_limit: int = MAX_HASH_PROBES,
) -> dict[str, int]:
    """Write one canonical tokenizer section at the stream's current position.

    The stream must be positioned at a 64-byte-aligned offset. Token byte strings
    are emitted one by one; the complete tokenizer section is never buffered.
    """
    if stream.tell() % 64:
        raise TokenizerExportError("tokenizer section must start at a 64-byte boundary")
    if isinstance(vocab_size, bool) or not isinstance(vocab_size, int) or vocab_size <= 0:
        raise TokenizerExportError("vocab_size must be a positive integer")
    if isinstance(max_probe_limit, bool) or not isinstance(max_probe_limit, int) or max_probe_limit < 0:
        raise TokenizerExportError("max_probe_limit must be a non-negative integer")

    try:
        with Path(tokenizer_json).open("r", encoding="utf-8") as source:
            tokenizer = json.load(source)
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise TokenizerExportError(f"cannot read tokenizer JSON: {exc}") from exc

    model = tokenizer.get("model") if isinstance(tokenizer, dict) else None
    if not isinstance(model, dict):
        raise TokenizerExportError("tokenizer JSON has no model object")
    vocab, merges = model.get("vocab"), model.get("merges")
    if not isinstance(vocab, dict) or not isinstance(merges, list):
        raise TokenizerExportError("tokenizer model vocab/merges have invalid types")

    if len(merges) >= HT_SIZE:
        raise TokenizerExportError("merge count must leave at least one empty hash slot")

    ids: set[int] = set()
    for piece, token_id in vocab.items():
        if not isinstance(piece, str) or isinstance(token_id, bool) or not isinstance(token_id, int):
            raise TokenizerExportError("vocabulary entries must map strings to integer IDs")
        if token_id < 0 or token_id >= vocab_size:
            raise TokenizerExportError(f"vocabulary ID {token_id} is outside vocab_size")
        if token_id in ids:
            raise TokenizerExportError(f"duplicate vocabulary ID {token_id}")
        ids.add(token_id)

    byte_map = _bytes_to_unicode()
    unicode_to_byte = {char: value for value, char in byte_map.items()}
    try:
        byte_ids = [vocab[byte_map[value]] for value in range(256)]
    except KeyError as exc:
        raise TokenizerExportError(f"missing byte token {exc.args[0]!r}") from exc
    if len(set(byte_ids)) != 256:
        raise TokenizerExportError("byte-to-token IDs must be distinct")
    if any(isinstance(value, bool) or not isinstance(value, int) or value < 0 or value >= vocab_size
           for value in byte_ids):
        raise TokenizerExportError("byte-to-token ID is outside vocab_size")

    token_raw = [b""] * vocab_size
    for piece, token_id in vocab.items():
        try:
            token_raw[token_id] = bytes(unicode_to_byte[char] for char in piece)
        except KeyError as exc:
            raise TokenizerExportError(
                f"token {piece!r} contains a non-byte-unicode character {exc.args[0]!r}"
            ) from exc

    added_tokens = tokenizer.get("added_tokens", [])
    if not isinstance(added_tokens, list):
        raise TokenizerExportError("added_tokens must be an array")
    for item in added_tokens:
        if not isinstance(item, dict):
            raise TokenizerExportError("added_tokens entries must be objects")
        token_id, text = item.get("id"), item.get("content")
        if isinstance(token_id, bool) or not isinstance(token_id, int) or not isinstance(text, str):
            raise TokenizerExportError("added token requires integer id and string content")
        if 0 <= token_id < vocab_size:
            token_raw[token_id] = text.encode("utf-8")

    offsets = array("I", [0])
    token_bytes_size = 0
    for raw in token_raw:
        token_bytes_size += len(raw)
        if token_bytes_size > U32_MAX:
            raise TokenizerExportError("concatenated token bytes exceed uint32 capacity")
        offsets.append(token_bytes_size)

    table = bytearray(struct.pack("<QII", 0, 0, EMPTY_RANK) * HT_SIZE)
    max_probe = 0
    for rank, merge in enumerate(merges):
        if isinstance(merge, list):
            if len(merge) != 2:
                raise TokenizerExportError(f"merge rank {rank} must have two pieces")
            left, right = merge
        elif isinstance(merge, str):
            pieces = merge.split(" ")
            if len(pieces) != 2:
                raise TokenizerExportError(f"merge rank {rank} must contain exactly two pieces")
            left, right = pieces
        else:
            raise TokenizerExportError(f"merge rank {rank} has an unsupported representation")
        if not isinstance(left, str) or not isinstance(right, str):
            raise TokenizerExportError(f"merge rank {rank} pieces must be strings")
        try:
            left_id, right_id = vocab[left], vocab[right]
            merged_id = vocab[left + right]
        except KeyError as exc:
            raise TokenizerExportError(f"merge rank {rank} references missing token {exc.args[0]!r}") from exc
        key = (left_id << 32) | right_id
        slot = ((key * FIB_MULT) & U64_MASK) >> (64 - HT_BITS)
        probes = 1
        while True:
            occupied_rank = struct.unpack_from("<I", table, slot * 16 + 12)[0]
            if occupied_rank == EMPTY_RANK:
                break
            occupied_key = struct.unpack_from("<Q", table, slot * 16)[0]
            if occupied_key == key:
                raise TokenizerExportError(f"duplicate BPE key at rank {rank}")
            slot = (slot + 1) & HT_MASK
            probes += 1
            if probes > max_probe_limit + 1:
                raise TokenizerExportError(
                    f"BPE probe displacement {probes - 1} exceeds limit {max_probe_limit}"
                )
        struct.pack_into("<QII", table, slot * 16, key, merged_id, rank)
        max_probe = max(max_probe, probes - 1)

    start = stream.tell()
    off_b2t = TOK_HEADER_SIZE
    off_offsets = align64(off_b2t + 256 * 4)
    off_bytes = align64(off_offsets + len(offsets) * 4)
    off_table = align64(off_bytes + token_bytes_size)
    section_size = align64(off_table + len(table))

    stream.write(b"\x00" * TOK_HEADER_SIZE)
    _write_padding(stream, start + off_b2t)
    stream.write(struct.pack("<256I", *byte_ids))
    _write_padding(stream, start + off_offsets)
    if offsets.itemsize != 4:
        raise TokenizerExportError("host array('I') is not 32-bit")
    if struct.pack("=I", 1) != struct.pack("<I", 1):
        offsets.byteswap()
    stream.write(offsets.tobytes())
    _write_padding(stream, start + off_bytes)
    for raw in token_raw:
        stream.write(raw)
    _write_padding(stream, start + off_table)
    stream.write(table)
    _write_padding(stream, start + section_size)
    end = stream.tell()
    if end - start != section_size:
        raise TokenizerExportError("internal tokenizer section-size mismatch")
    stream.seek(start)
    stream.write(struct.pack("<4Q", off_b2t, off_offsets, off_bytes, off_table))
    stream.seek(end)
    return {
        "section_bytes": section_size,
        "token_bytes": token_bytes_size,
        "merge_entries": len(merges),
        "max_displaced_probes": max_probe,
    }
