#!/usr/bin/env python3
"""Compare an ASMBIN tokenizer byte-for-byte with its source tokenizer.json.

This is an export-integrity check, separate from the ASMBIN structural guard.
It reproduces the pinned upstream exporter's byte-to-token, token-byte and
Fibonacci/open-addressed BPE-table construction using only the Python stdlib.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import mmap
import struct
import sys

import asmbin_validate as av


def bytes_to_unicode() -> dict[int, str]:
    bs = (
        list(range(ord("!"), ord("~") + 1))
        + list(range(ord("¡"), ord("¬") + 1))
        + list(range(ord("®"), ord("ÿ") + 1))
    )
    cs = bs[:]
    n = 0
    for byte in range(256):
        if byte not in bs:
            bs.append(byte)
            cs.append(256 + n)
            n += 1
    return dict(zip(bs, [chr(code) for code in cs]))


def fail(message: str) -> None:
    raise av.ValidationError(message)


def build_expected(tokenizer: dict, vocab_size: int) -> tuple[bytes, bytes, bytes, bytes, int, int]:
    model = tokenizer.get("model")
    if not isinstance(model, dict):
        fail("tokenizer.json has no model object")
    vocab = model.get("vocab")
    merges = model.get("merges")
    if not isinstance(vocab, dict) or not isinstance(merges, list):
        fail("tokenizer.json model.vocab/model.merges have invalid types")

    ids: set[int] = set()
    for piece, token_id in vocab.items():
        if not isinstance(piece, str) or not isinstance(token_id, int) or isinstance(token_id, bool):
            fail("vocabulary entries must map strings to integer IDs")
        if token_id < 0 or token_id >= vocab_size:
            fail(f"vocabulary token ID {token_id} is outside ASMBIN vocab_size")
        if token_id in ids:
            fail(f"duplicate vocabulary token ID {token_id}")
        ids.add(token_id)

    b2u = bytes_to_unicode()
    u2b = {char: byte for byte, char in b2u.items()}
    try:
        byte_ids = [vocab[b2u[byte]] for byte in range(256)]
    except KeyError as exc:
        fail(f"byte-to-token vocabulary entry is missing: {exc.args[0]!r}")
    if len(set(byte_ids)) != 256:
        fail("source byte-to-token IDs are not distinct")
    byte_to_tok = struct.pack("<256I", *byte_ids)

    token_raw = [b""] * vocab_size
    for piece, token_id in vocab.items():
        try:
            token_raw[token_id] = bytes(u2b[char] for char in piece)
        except KeyError as exc:
            fail(f"vocabulary token {piece!r} contains a non-byte-unicode character {exc.args[0]!r}")

    added_tokens = tokenizer.get("added_tokens", [])
    if not isinstance(added_tokens, list):
        fail("tokenizer.json added_tokens must be an array")
    for item in added_tokens:
        if not isinstance(item, dict):
            fail("added_tokens entries must be objects")
        token_id = item.get("id")
        content = item.get("content")
        if not isinstance(token_id, int) or isinstance(token_id, bool):
            fail("added token ID must be an integer")
        if not isinstance(content, str):
            fail("added token content must be a string")
        if 0 <= token_id < vocab_size:
            token_raw[token_id] = content.encode("utf-8")

    offsets = [0]
    token_chunks: list[bytes] = []
    cursor = 0
    for raw in token_raw:
        token_chunks.append(raw)
        cursor += len(raw)
        if cursor > av.U32_MAX:
            fail("concatenated token bytes exceed uint32 offset capacity")
        offsets.append(cursor)
    token_bytes = b"".join(token_chunks)
    token_offsets = struct.pack(f"<{vocab_size + 1}I", *offsets)

    empty = struct.pack("<QII", 0, 0, av.EMPTY_RANK)
    table = bytearray(empty * av.HASH_SIZE)
    seen_keys: set[int] = set()
    max_probe = 0
    for rank, merge in enumerate(merges):
        if isinstance(merge, list):
            if len(merge) != 2:
                fail(f"merge rank {rank} must contain exactly two token strings")
            left, right = merge
        elif isinstance(merge, str):
            parts = merge.split(" ")
            if len(parts) != 2:
                fail(f"merge rank {rank} must contain exactly two space-separated token strings")
            left, right = parts
        else:
            fail(f"merge rank {rank} has an unsupported representation")
        if not isinstance(left, str) or not isinstance(right, str):
            fail(f"merge rank {rank} token pieces must be strings")
        try:
            left_id, right_id = vocab[left], vocab[right]
            merged_id = vocab[left + right]
        except KeyError as exc:
            fail(f"merge rank {rank} references missing vocabulary token {exc.args[0]!r}")
        key = (left_id << 32) | right_id
        if key in seen_keys:
            fail(f"duplicate source BPE key at rank {rank}")
        seen_keys.add(key)
        slot = ((key * av.FIB_MULT) & av.U64_MAX) >> (64 - av.HASH_BITS)
        probes = 1
        while struct.unpack_from("<I", table, slot * 16 + 12)[0] != av.EMPTY_RANK:
            slot = (slot + 1) & av.HASH_MASK
            probes += 1
            if probes > av.HASH_SIZE:
                fail("source BPE merge table is full")
        displaced = probes - 1
        max_probe = max(max_probe, displaced)
        if displaced > av.MAX_HASH_PROBES:
            fail(f"source BPE probe chain exceeds guard limit at rank {rank}: {displaced}")
        struct.pack_into("<QII", table, slot * 16, key, merged_id, rank)

    return byte_to_tok, token_offsets, token_bytes, bytes(table), len(merges), max_probe


def sha256_file(path: str) -> str:
    digest = hashlib.sha256()
    with open(path, "rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def check(asmbin_path: str, tokenizer_path: str) -> dict:
    report = av.validate_file(asmbin_path)
    with open(tokenizer_path, "rb") as source:
        tokenizer_raw = source.read()
    try:
        tokenizer = json.loads(tokenizer_raw)
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        fail(f"cannot parse tokenizer.json: {exc}")

    h = report["header"]
    expected_b2t, expected_offsets, expected_bytes, expected_table, merges, max_probe = build_expected(
        tokenizer, h["vocab_size"]
    )
    with open(asmbin_path, "rb") as artifact:
        with mmap.mmap(artifact.fileno(), 0, access=mmap.ACCESS_READ) as mapped:
            start, end = h["off_tokenizer"], h["off_embed"]
            section = memoryview(mapped)[start:end]
            off_b2t, off_offsets, off_bytes, off_ht = struct.unpack_from("<4Q", section, 0)
            actual_b2t = bytes(section[off_b2t:off_b2t + 256 * 4])
            actual_offsets = bytes(section[off_offsets:off_offsets + (h["vocab_size"] + 1) * 4])
            last_token_byte = struct.unpack_from("<I", actual_offsets, h["vocab_size"] * 4)[0]
            actual_bytes = bytes(section[off_bytes:off_bytes + last_token_byte])
            actual_table = bytes(section[off_ht:off_ht + av.HASH_SIZE * 16])
            if actual_b2t != expected_b2t:
                fail("ASMBIN byte_to_tok differs from tokenizer.json")
            if actual_offsets != expected_offsets:
                fail("ASMBIN token_offsets differ from tokenizer.json")
            if actual_bytes != expected_bytes:
                fail("ASMBIN token byte strings differ from tokenizer.json")
            if actual_table != expected_table:
                fail("ASMBIN BPE merge table differs from tokenizer.json")
            del section

    return {
        "valid": True,
        "asmbin_sha256": sha256_file(asmbin_path),
        "tokenizer_sha256": hashlib.sha256(tokenizer_raw).hexdigest(),
        "vocab_size": h["vocab_size"],
        "merge_entries": merges,
        "max_displaced_probes": max_probe,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Verify ASMBIN tokenizer data against its source tokenizer.json")
    parser.add_argument("asmbin", help="ASMBIN v1/v2 file")
    parser.add_argument("tokenizer_json", help="matching source tokenizer.json")
    parser.add_argument("--json", action="store_true", help="print machine-readable JSON")
    args = parser.parse_args(argv)
    try:
        result = check(args.asmbin, args.tokenizer_json)
    except (OSError, av.ValidationError, struct.error, OverflowError) as exc:
        print(f"TOKENIZER MISMATCH: {exc}", file=sys.stderr)
        return 2
    if args.json:
        print(json.dumps(result, indent=2, sort_keys=True))
    else:
        print("ASMBIN tokenizer matches tokenizer.json")
        print(f"vocab={result['vocab_size']} merges={result['merge_entries']} max_displaced_probes={result['max_displaced_probes']}")
        print(f"ASMBIN SHA-256: {result['asmbin_sha256']}")
        print(f"tokenizer.json SHA-256: {result['tokenizer_sha256']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
