from __future__ import annotations

import io
import json
import struct
import tempfile
import unittest
from pathlib import Path
import sys

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))

from asmbin_stream_tokenizer import (
    TOK_HEADER_SIZE,
    TokenizerExportError,
    _bytes_to_unicode,
    write_tokenizer_section,
)
from asmbin_tokenizer_check import build_expected


class StreamingTokenizerWriterTests(unittest.TestCase):
    def _fixture(self, root: Path) -> Path:
        byte_map = _bytes_to_unicode()
        vocab = {byte_map[value]: value for value in range(256)}
        vocab["ab"] = 256
        path = root / "tokenizer.json"
        path.write_text(json.dumps({
            "model": {"vocab": vocab, "merges": [["a", "b"]]},
            "added_tokens": [],
        }), encoding="utf-8")
        return path

    def test_section_matches_independent_tokenizer_builder(self):
        with tempfile.TemporaryDirectory() as tmp:
            tokenizer_path = self._fixture(Path(tmp))
            stream = io.BytesIO()
            stream.write(b"\x00" * 128)
            report = write_tokenizer_section(stream, tokenizer_path, 257)
            raw = stream.getvalue()[128:]
            off_b2t, off_offsets, off_bytes, off_table = struct.unpack_from("<4Q", raw, 0)
            expected_b2t, expected_offsets, expected_bytes, expected_table, merges, max_probe = (
                build_expected(json.loads(tokenizer_path.read_text(encoding="utf-8")), 257)
            )
            self.assertEqual(raw[off_b2t:off_b2t + 1024], expected_b2t)
            self.assertEqual(raw[off_offsets:off_offsets + len(expected_offsets)], expected_offsets)
            self.assertEqual(raw[off_bytes:off_bytes + len(expected_bytes)], expected_bytes)
            self.assertEqual(raw[off_table:off_table + len(expected_table)], expected_table)
            self.assertEqual(report["merge_entries"], merges)
            self.assertEqual(report["max_displaced_probes"], max_probe)
            self.assertEqual(report["section_bytes"], len(raw))
            self.assertEqual(len(raw) % 64, 0)
            self.assertEqual(TOK_HEADER_SIZE, 64)

    def test_rejects_non_aligned_start_before_writing(self):
        with tempfile.TemporaryDirectory() as tmp:
            tokenizer_path = self._fixture(Path(tmp))
            stream = io.BytesIO()
            stream.write(b"x")
            with self.assertRaisesRegex(TokenizerExportError, "64-byte boundary"):
                write_tokenizer_section(stream, tokenizer_path, 257)
            self.assertEqual(stream.getvalue(), b"x")

    def test_rejects_missing_byte_token(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "tokenizer.json"
            path.write_text(json.dumps({
                "model": {"vocab": {"ab": 0}, "merges": []},
                "added_tokens": [],
            }), encoding="utf-8")
            with self.assertRaisesRegex(TokenizerExportError, "missing byte token"):
                write_tokenizer_section(io.BytesIO(b"\x00" * 128), path, 1)


if __name__ == "__main__":
    unittest.main()
