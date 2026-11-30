import base64
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import asmbin_validate as av
import asmbin_tokenizer_check as tc


def make_fixture(version=2, vocab=256, *, untied=False):
    dim, hidden, layers = 32, 32, 1
    heads = kv_heads = 1
    head_dim = 32
    flags = av.FLAG_QK_NORM | (av.FLAG_FP16_SCALES if version == 2 else 0)
    if not untied:
        flags |= av.FLAG_TIED_EMB
    off_tok = av.HEADER_SIZE
    off_b2t = av.TOKENIZER_HEADER_SIZE
    off_offsets = av.align64(off_b2t + 256 * 4)
    off_bytes = av.align64(off_offsets + (vocab + 1) * 4)
    off_ht = av.align64(off_bytes)
    tok_len = av.align64(off_ht + av.HASH_SIZE * 16)
    off_embed = av.align64(off_tok + tok_len)
    emb_size = vocab * av.row_bytes(dim, version)
    off_layers = av.align64(off_embed + emb_size)
    h = av.Header(version, dim, hidden, layers, heads, kv_heads, head_dim,
                  vocab, 64, 1e-6, 10000.0, 1, 2, av.HASH_MASK, flags,
                  off_tok, off_embed, off_layers, 0, 0, 0)
    stride, _ = av.layer_layout(h)
    off_final = off_layers + layers * stride
    final_end = av.align64(off_final + dim * 4)
    off_lm_head = final_end if untied else 0
    lm_head_size = vocab * av.row_bytes(dim, version) if untied else 0
    file_size = av.align64(off_lm_head + lm_head_size) if untied else final_end
    h = av.Header(version, dim, hidden, layers, heads, kv_heads, head_dim,
                  vocab, 64, 1e-6, 10000.0, 1, 2, av.HASH_MASK, flags,
                  off_tok, off_embed, off_layers, stride, off_final, file_size, off_lm_head)

    data = bytearray(file_size)
    av.HEADER.pack_into(
        data, 0, av.MAGIC, version, dim, hidden, layers, heads, kv_heads,
        head_dim, vocab, 64, 1e-6, 10000.0, 1, 2, av.HASH_MASK, flags,
        off_tok, off_embed, off_layers, stride, off_final, file_size, off_lm_head, b"\0" * 8
    )
    struct.pack_into("<4Q", data, off_tok, off_b2t, off_offsets, off_bytes, off_ht)
    struct.pack_into("<256I", data, off_tok + off_b2t, *range(256))
    struct.pack_into(f"<{vocab + 1}I", data, off_tok + off_offsets, *([0] * (vocab + 1)))
    empty_slot = struct.pack("<QII", 0, 0, av.EMPTY_RANK)
    ht_start = off_tok + off_ht
    data[ht_start:ht_start + av.HASH_SIZE * 16] = empty_slot * av.HASH_SIZE
    return data


BPE_BOUNDARY_PAIRS_B64 = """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"""


def make_bpe_probe_fixture(count):
    """Build a collision cluster with exactly count-1 displaced probes."""
    if count not in (1025, 1026):
        raise ValueError("count must be 1025 or 1026")
    pairs = struct.unpack("<2052H", base64.b64decode(BPE_BOUNDARY_PAIRS_B64))
    data = make_fixture(vocab=32768)
    off_tok = av.HEADER.unpack_from(data, 0)[16]
    off_ht = struct.unpack_from("<4Q", data, off_tok)[3]
    table = off_tok + off_ht
    home = 288614
    for rank in range(count):
        left, right = pairs[rank * 2:rank * 2 + 2]
        key = (left << 32) | right
        calculated_home = ((key * av.FIB_MULT) & av.U64_MAX) >> (64 - av.HASH_BITS)
        if calculated_home != home:
            raise AssertionError(f"boundary fixture key {rank} has unexpected home slot")
        slot = home
        while struct.unpack_from("<I", data, table + slot * 16 + 12)[0] != av.EMPTY_RANK:
            slot = (slot + 1) & av.HASH_MASK
        struct.pack_into("<QII", data, table + slot * 16, key, 256 + rank, rank)
    return data


def rewrite_header(data, **changes):
    values = list(av.HEADER.unpack_from(data, 0))
    names = ["magic", "version", "dim", "hidden_dim", "n_layers", "n_heads",
             "n_kv_heads", "head_dim", "vocab_size", "max_seq_len",
             "rms_norm_eps", "rope_theta", "eos_1", "eos_2", "ht_mask",
             "flags", "off_tokenizer", "off_embed", "off_layers",
             "layer_stride", "off_final_norm", "file_size", "off_lm_head", "reserved"]
    for key, value in changes.items():
        values[names.index(key)] = value
    av.HEADER.pack_into(data, 0, *values)


class AsmbinValidatorTests(unittest.TestCase):
    def make_tokenizer_check_pair(self):
        data = make_fixture(vocab=257)
        byte_map = tc.bytes_to_unicode()
        vocab = {byte_map[byte]: byte for byte in range(256)}
        vocab["xy"] = 256
        tokenizer = {
            "model": {"vocab": vocab, "merges": ["x y"]},
            "added_tokens": [{"id": token_id, "content": ""} for token_id in range(257)],
        }
        off_tok = av.HEADER.unpack_from(data, 0)[16]
        off_ht = struct.unpack_from("<4Q", data, off_tok)[3]
        key = (vocab["x"] << 32) | vocab["y"]
        slot = ((key * av.FIB_MULT) & av.U64_MAX) >> (64 - av.HASH_BITS)
        struct.pack_into("<QII", data, off_tok + off_ht + slot * 16, key, 256, 0)
        return data, tokenizer, off_tok, off_ht, slot

    def test_tokenizer_json_checker_accepts_exact_export(self):
        data, tokenizer, _off_tok, _off_ht, _slot = self.make_tokenizer_check_pair()
        with tempfile.TemporaryDirectory() as tmp:
            asmbin_path = Path(tmp) / "fixture.asmbin"
            tokenizer_path = Path(tmp) / "tokenizer.json"
            asmbin_path.write_bytes(data)
            tokenizer_path.write_text(json.dumps(tokenizer), encoding="utf-8")
            report = tc.check(str(asmbin_path), str(tokenizer_path))
        self.assertTrue(report["valid"])
        self.assertEqual(report["merge_entries"], 1)
        self.assertEqual(report["max_displaced_probes"], 0)
        self.assertEqual(len(report["asmbin_sha256"]), 64)
        self.assertEqual(len(report["tokenizer_sha256"]), 64)

    def test_tokenizer_json_checker_rejects_wrong_merged_token(self):
        data, tokenizer, off_tok, off_ht, slot = self.make_tokenizer_check_pair()
        struct.pack_into("<I", data, off_tok + off_ht + slot * 16 + 8, 255)
        with tempfile.TemporaryDirectory() as tmp:
            asmbin_path = Path(tmp) / "fixture.asmbin"
            tokenizer_path = Path(tmp) / "tokenizer.json"
            asmbin_path.write_bytes(data)
            tokenizer_path.write_text(json.dumps(tokenizer), encoding="utf-8")
            with self.assertRaisesRegex(av.ValidationError, "BPE merge table differs"):
                tc.check(str(asmbin_path), str(tokenizer_path))

    def test_read_only_mmap_file_path(self):
        data = make_fixture()
        with tempfile.NamedTemporaryFile() as tmp:
            tmp.write(data)
            tmp.flush()
            report = av.validate_file(tmp.name)
        self.assertTrue(report["valid"])

    def test_valid_v1(self):
        report = av.validate_buffer(make_fixture(1))
        self.assertTrue(report["valid"])
        self.assertEqual(report["header"]["version"], 1)

    def test_valid_v2(self):
        report = av.validate_buffer(make_fixture(2))
        self.assertTrue(report["valid"])
        self.assertEqual(report["header"]["version"], 2)

    def test_truncated_header(self):
        for size in (0, 4, 127):
            with self.subTest(size=size):
                with self.assertRaisesRegex(av.ValidationError, "truncated header"):
                    av.validate_buffer(b"\0" * size)

    def test_bad_magic_and_version(self):
        data = make_fixture()
        rewrite_header(data, magic=b"NOPE")
        with self.assertRaisesRegex(av.ValidationError, "magic"):
            av.validate_buffer(data)
        data = make_fixture()
        rewrite_header(data, version=3)
        with self.assertRaisesRegex(av.ValidationError, "version"):
            av.validate_buffer(data)

    def test_version_scale_flag_mismatch(self):
        data = make_fixture(2)
        rewrite_header(data, flags=av.FLAG_TIED_EMB | av.FLAG_QK_NORM)
        with self.assertRaisesRegex(av.ValidationError, "scale flag"):
            av.validate_buffer(data)

    def test_unknown_flags_and_reserved_bytes(self):
        data = make_fixture()
        h = av.HEADER.unpack_from(data, 0)
        rewrite_header(data, flags=h[15] | 0x80000000)
        with self.assertRaisesRegex(av.ValidationError, "unknown header flag"):
            av.validate_buffer(data)
        data = make_fixture()
        data[120] = 1
        with self.assertRaisesRegex(av.ValidationError, "reserved header"):
            av.validate_buffer(data)

    def test_untied_embeddings_rejected(self):
        data = make_fixture()
        rewrite_header(data, flags=av.FLAG_QK_NORM | av.FLAG_FP16_SCALES)
        with self.assertRaisesRegex(av.ValidationError, "nonzero off_lm_head"):
            av.validate_buffer(data)

    def test_accepts_untied_lm_head_layout(self):
        data = make_fixture(untied=True)
        report = av.validate_buffer(data)
        self.assertTrue(report["valid"])
        self.assertFalse(report["header"]["flags"] & av.FLAG_TIED_EMB)
        self.assertGreater(report["header"]["off_lm_head"], 0)
        self.assertEqual(
            report["layout"]["lm_head_bytes"],
            report["header"]["vocab_size"] * av.row_bytes(report["header"]["dim"], 2),
        )

    def test_rejects_untied_header_without_lm_head_offset(self):
        data = make_fixture()
        rewrite_header(data, flags=av.FLAG_QK_NORM | av.FLAG_FP16_SCALES, off_lm_head=0)
        with self.assertRaisesRegex(av.ValidationError, "nonzero off_lm_head"):
            av.validate_buffer(data)

    def test_rejects_tied_header_with_lm_head_offset(self):
        data = make_fixture(untied=True)
        rewrite_header(data, flags=av.FLAG_TIED_EMB | av.FLAG_QK_NORM | av.FLAG_FP16_SCALES)
        with self.assertRaisesRegex(av.ValidationError, "require off_lm_head=0"):
            av.validate_buffer(data)

    def test_rejects_noncanonical_lm_head_offset(self):
        data = make_fixture(untied=True)
        header = av.HEADER.unpack_from(data, 0)
        rewrite_header(data, off_lm_head=header[22] + 64)
        with self.assertRaisesRegex(av.ValidationError, "immediately follow final norm"):
            av.validate_buffer(data)

    def test_file_size_mismatch(self):
        data = make_fixture()
        rewrite_header(data, file_size=len(data) - 64)
        with self.assertRaisesRegex(av.ValidationError, "file_size"):
            av.validate_buffer(data)

    def test_zero_dimension_and_head_divisibility(self):
        data = make_fixture()
        rewrite_header(data, dim=0)
        with self.assertRaisesRegex(av.ValidationError, "dim"):
            av.validate_buffer(data)
        data = make_fixture()
        rewrite_header(data, n_kv_heads=2)
        with self.assertRaisesRegex(av.ValidationError, "divisible"):
            av.validate_buffer(data)

    def test_runtime_buffer_overflow(self):
        data = make_fixture()
        rewrite_header(data, n_layers=0xFFFFFFFF, max_seq_len=0xFFFFFFFF)
        with self.assertRaisesRegex(av.ValidationError, "KV-cache size"):
            av.validate_buffer(data)

    def test_q8_k_constraints(self):
        data = make_fixture()
        rewrite_header(data, dim=48)
        with self.assertRaisesRegex(av.ValidationError, "multiple of 32"):
            av.validate_buffer(data)
        data = make_fixture()
        rewrite_header(data, n_heads=513)
        with self.assertRaisesRegex(av.ValidationError, "Q8_MAX_K"):
            av.validate_buffer(data)

    def test_tokenizer_byte_id_out_of_range(self):
        data = make_fixture()
        off_tok = av.HEADER.unpack_from(data, 0)[16]
        off_b2t = struct.unpack_from("<Q", data, off_tok)[0]
        struct.pack_into("<I", data, off_tok + off_b2t, 256)
        with self.assertRaisesRegex(av.ValidationError, "byte_to_tok"):
            av.validate_buffer(data)

    def test_non_monotonic_token_offsets(self):
        data = make_fixture()
        off_tok = av.HEADER.unpack_from(data, 0)[16]
        off_offsets = struct.unpack_from("<4Q", data, off_tok)[1]
        struct.pack_into("<III", data, off_tok + off_offsets, 0, 1, 0)
        with self.assertRaisesRegex(av.ValidationError, "not monotonic"):
            av.validate_buffer(data)

    def test_valid_bpe_probe_chain_above_128(self):
        # 130 distinct (left,right) IDs deliberately share one Fibonacci
        # home slot. The final entry requires 129 displaced probes.
        encoded = "+VvXOmV16UwXDPchtUUdRD40TjpmGm4Q5BWTbOgldDdTZv9rnFDRW2oWvD4EVVFFPkzVIc5XoXFzb0EFagCvfChCWiXkL5R5WyKxGCwhcA5XQt4cSS9CapRcKUr6ARkRynFgBZEIlxfKWdkduQ4mawttO0HOba4zKSFPc5d3CAU+NQtNgnyQJTsx9mb9PSRc/R8vBPJ4rGskeg4RSGpOKbEwixttNY9EJQsAOI1F/GDAOqMDbHCbA4on5m1Bb5xyYlYWR9YWilYMGC51py6NRgwv+Ek+Tk9HVCTIKTM5WgryQXMZ1jFIdvMI4X8TLCQmKEMXOD42yF9bJqVjahg2ZF86enl4ScduIglld8pyHRjDdq5OtSpfJNkYJRcAWsApylgcCy8/hgHyeWl+lECuFx4MWja4R7gEkSQSSl52Q0vyRiR3MyKQNXtkpimqZ2FZMB84YixYqWAXKux5Ey6eS+d7Pha/flRronE/IixAInlaevUcXl95dh4mW0PkROQoaVZ5W+8+G0Yke8sjlFqvJBotRE2xe1cKkT1WRARvUlIsPetAGmCJVJ9u507kYF9bE0lca3dPFAEBUTxfvA5HBh4k4R3ufF49+jhSY8NAMg+fcGF05BTWWXsWowKqF+QMoBgdcMs4zmsFGMtgTEveN8AmEGc6VThRWnk4CnwPmV2qMCgHLAdvAQ=="
        pairs = struct.unpack("<260H", base64.b64decode(encoded))
        data = make_fixture(vocab=32768)
        off_tok = av.HEADER.unpack_from(data, 0)[16]
        off_ht = struct.unpack_from("<4Q", data, off_tok)[3]
        table = off_tok + off_ht
        for rank in range(130):
            left, right = pairs[rank * 2:rank * 2 + 2]
            key = (left << 32) | right
            slot = ((key * av.FIB_MULT) & av.U64_MAX) >> (64 - av.HASH_BITS)
            while struct.unpack_from("<I", data, table + slot * 16 + 12)[0] != av.EMPTY_RANK:
                slot = (slot + 1) & av.HASH_MASK
            struct.pack_into("<QII", data, table + slot * 16, key, 256 + rank, rank)
        report = av.validate_buffer(data)
        self.assertEqual(report["layout"]["merge_entries"], 130)

        # Exercise the exact accept/reject boundary independently of the
        # production cap: 129 displaced slots pass at 129 and fail at 128.
        # The production constant remains 1024; a 1025-entry collision
        # fixture is still required to exercise that exact production edge.
        from unittest.mock import patch
        with patch.object(av, "MAX_HASH_PROBES", 129):
            self.assertTrue(av.validate_buffer(data)["valid"])
        with patch.object(av, "MAX_HASH_PROBES", 128):
            with self.assertRaisesRegex(av.ValidationError, "exceeds safety limit"):
                av.validate_buffer(data)

    def test_bpe_probe_limit_exact_1024_accept_1025_reject(self):
        accepted = make_bpe_probe_fixture(1025)  # 1024 displaced probes
        report = av.validate_buffer(accepted)
        self.assertEqual(report["layout"]["merge_entries"], 1025)

        rejected = make_bpe_probe_fixture(1026)  # 1025 displaced probes
        with self.assertRaisesRegex(av.ValidationError, "exceeds safety limit"):
            av.validate_buffer(rejected)

    def test_valid_bpe_entry_and_broken_probe_chain(self):
        data = make_fixture()
        off_tok = av.HEADER.unpack_from(data, 0)[16]
        off_ht = struct.unpack_from("<4Q", data, off_tok)[3]
        struct.pack_into("<QII", data, off_tok + off_ht, 0, 1, 0)
        self.assertTrue(av.validate_buffer(data)["valid"])

        data = make_fixture()
        struct.pack_into("<QII", data, off_tok + off_ht + 16, 0, 1, 0)
        with self.assertRaisesRegex(av.ValidationError, "probe chain"):
            av.validate_buffer(data)

    def test_duplicate_bpe_key(self):
        data = make_fixture()
        off_tok = av.HEADER.unpack_from(data, 0)[16]
        off_ht = struct.unpack_from("<4Q", data, off_tok)[3]
        struct.pack_into("<QII", data, off_tok + off_ht, 0, 1, 0)
        struct.pack_into("<QII", data, off_tok + off_ht + 16, 0, 2, 1)
        with self.assertRaisesRegex(av.ValidationError, "duplicate BPE key"):
            av.validate_buffer(data)

    def test_byte_to_tok_ids_must_be_unique(self):
        data = make_fixture()
        off_tok = av.HEADER.unpack_from(data, 0)[16]
        off_b2t = struct.unpack_from("<Q", data, off_tok)[0]
        struct.pack_into("<I", data, off_tok + off_b2t + 4, 0)
        with self.assertRaisesRegex(av.ValidationError, "distinct token IDs"):
            av.validate_buffer(data)

    def test_duplicate_bpe_ranks_are_rejected(self):
        data = make_fixture()
        off_tok = av.HEADER.unpack_from(data, 0)[16]
        off_ht = struct.unpack_from("<4Q", data, off_tok)[3]
        entries = [(0, 1, 10, 0), (0, 2, 11, 0)]
        for left, right, merged, rank in entries:
            key = (left << 32) | right
            slot = ((key * av.FIB_MULT) & av.U64_MAX) >> (64 - av.HASH_BITS)
            while struct.unpack_from("<I", data, off_tok + off_ht + slot * 16 + 12)[0] != av.EMPTY_RANK:
                slot = (slot + 1) & av.HASH_MASK
            struct.pack_into("<QII", data, off_tok + off_ht + slot * 16, key, merged, rank)
        with self.assertRaisesRegex(av.ValidationError, "duplicate BPE rank"):
            av.validate_buffer(data)

    def test_bpe_ranks_must_be_contiguous_from_zero(self):
        data = make_fixture()
        off_tok = av.HEADER.unpack_from(data, 0)[16]
        off_ht = struct.unpack_from("<4Q", data, off_tok)[3]
        for left, right, merged, rank in ((0, 1, 10, 0), (0, 2, 11, 2)):
            key = (left << 32) | right
            slot = ((key * av.FIB_MULT) & av.U64_MAX) >> (64 - av.HASH_BITS)
            while struct.unpack_from("<I", data, off_tok + off_ht + slot * 16 + 12)[0] != av.EMPTY_RANK:
                slot = (slot + 1) & av.HASH_MASK
            struct.pack_into("<QII", data, off_tok + off_ht + slot * 16, key, merged, rank)
        with self.assertRaisesRegex(av.ValidationError, "unique and contiguous"):
            av.validate_buffer(data)

    def test_merge_id_out_of_range(self):
        data = make_fixture()
        off_tok = av.HEADER.unpack_from(data, 0)[16]
        off_ht = struct.unpack_from("<4Q", data, off_tok)[3]
        struct.pack_into("<QII", data, off_tok + off_ht, 0, 256, 0)
        with self.assertRaisesRegex(av.ValidationError, "merge-table"):
            av.validate_buffer(data)

    def test_bad_layer_stride_and_offsets(self):
        data = make_fixture()
        h = av.HEADER.unpack_from(data, 0)
        rewrite_header(data, layer_stride=h[19] + 64)
        with self.assertRaisesRegex(av.ValidationError, "layer_stride"):
            av.validate_buffer(data)
        data = make_fixture()
        rewrite_header(data, off_layers=len(data) + 64)
        with self.assertRaises(av.ValidationError):
            av.validate_buffer(data)

    def test_versioned_qwen3_profile_registry(self):
        root = Path(__file__).resolve().parents[1]
        schema = json.loads((root / "profiles" / "model-profile.schema.json").read_text())
        registry = json.loads((root / "profiles" / "qwen3-profiles.json").read_text())
        self.assertEqual(schema["properties"]["schema_version"]["const"], 1)
        self.assertEqual(registry["schema_version"], 1)
        profiles = {p["profile_id"]: p for p in registry["profiles"]}
        self.assertEqual(set(profiles), {
            "qwen3-0.6b", "qwen3-4b", "qwen3-8b", "qwen3-14b", "qwen3-32b"
        })
        self.assertEqual(profiles["qwen3-0.6b"]["status"], "validated")
        self.assertEqual(profiles["qwen3-4b"]["status"], "audited")
        for size in ("8b", "14b", "32b"):
            self.assertEqual(profiles[f"qwen3-{size}"]["status"], "planned")
        self.assertIsNotNone(profiles["qwen3-8b"]["architecture"])
        self.assertEqual(profiles["qwen3-8b"]["architecture"]["hidden_size"], 4096)
        self.assertEqual(profiles["qwen3-8b"]["architecture"]["vocab_size"], 151936)
        self.assertFalse(profiles["qwen3-8b"]["architecture"]["tie_word_embeddings"])
        for size in ("14b", "32b"):
            self.assertIsNone(profiles[f"qwen3-{size}"]["architecture"])
        for profile in profiles.values():
            arch = profile["architecture"]
            if arch is None:
                continue
            h = av.Header(2, arch["hidden_size"], arch["intermediate_size"],
                          arch["num_hidden_layers"], arch["num_attention_heads"],
                          arch["num_key_value_heads"], arch["head_dim"],
                          arch["vocab_size"], 4096, 1e-6, 10000.0,
                          151645, 151643, av.HASH_MASK,
                          av.FLAG_TIED_EMB | av.FLAG_QK_NORM | av.FLAG_FP16_SCALES,
                          128, 0, 0, 0, 0, 0)
            av.validate_dimensions(h)

    def test_qwen3_06b_layer_stride_matches_exporter_norm_layout(self):
        h = av.Header(
            2, 1024, 3072, 28, 16, 8, 128, 151936, 4096,
            1e-6, 10000.0, 151645, 151643, av.HASH_MASK,
            av.FLAG_TIED_EMB | av.FLAG_QK_NORM | av.FLAG_FP16_SCALES,
            128, 0, 0, 0, 0, 0,
        )
        stride, _ = av.layer_layout(h)
        self.assertEqual(stride, 16_720_896)

    def test_qwen3_profiles_do_not_assume_dim_equals_q_dim(self):
        profiles = [
            (1024, 3072, 28, 16, 8, 128),
            (2560, 9728, 36, 32, 8, 128),
        ]
        for dim, hidden, layers, heads, kv_heads, head_dim in profiles:
            h = av.Header(2, dim, hidden, layers, heads, kv_heads, head_dim,
                          151936, 4096, 1e-6, 10000.0, 151645, 151643,
                          av.HASH_MASK, av.FLAG_QK_NORM | av.FLAG_FP16_SCALES,
                          128, 0, 0, 0, 0, 0)
            av.validate_dimensions(h)
        self.assertNotEqual(2560, 32 * 128)


if __name__ == "__main__":
    unittest.main(verbosity=2)
