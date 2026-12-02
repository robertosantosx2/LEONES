from __future__ import annotations

import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))

from hf_safetensors_header_preflight import RemotePreflightError, write_sparse_shard


class HFSafetensorsHeaderPreflightTests(unittest.TestCase):
    def _fixture(self):
        header = json.dumps({
            "tensor.weight": {
                "dtype": "F32",
                "shape": [2],
                "data_offsets": [0, 8],
            }
        }, separators=(",", ":")).encode("utf-8")
        prefix = struct.pack("<Q", len(header))
        total_size = len(prefix) + len(header) + 8
        full = prefix + header + b"\x00" * 8
        return full, total_size, len(header)

    def test_fetches_only_prefix_and_json_header_into_sparse_file(self):
        full, total_size, header_size = self._fixture()
        calls = []

        def fake_range(_url, start, end):
            calls.append((start, end))
            return full[start:end + 1], total_size

        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "model.safetensors"
            report = write_sparse_shard(path, "https://example.invalid/shard", fake_range)
            self.assertEqual(calls, [(0, 7), (8, 7 + header_size)])
            self.assertEqual(path.stat().st_size, total_size)
            self.assertEqual(report["header_bytes"], 8 + header_size)
            self.assertEqual(report["tensor_count"], 1)
            self.assertEqual(report["dtype_counts"], {"F32": 1})
            with path.open("rb") as source:
                self.assertEqual(source.read(8 + header_size), full[:8 + header_size])

    def test_rejects_range_response_that_changes_shard_size(self):
        full, total_size, header_size = self._fixture()
        calls = {"count": 0}

        def changed_size(_url, start, end):
            calls["count"] += 1
            reported = total_size if calls["count"] == 1 else total_size + 1
            return full[start:end + 1], reported

        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaisesRegex(RemotePreflightError, "size changed"):
                write_sparse_shard(
                    Path(tmp) / "model.safetensors",
                    "https://example.invalid/shard",
                    changed_size,
                )

    def test_rejects_unreasonable_header_length_before_second_range(self):
        prefix = struct.pack("<Q", 64 * 1024 * 1024 + 1)
        calls = []

        def too_large(_url, start, end):
            calls.append((start, end))
            return prefix, 100_000_000

        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaisesRegex(RemotePreflightError, "unreasonable"):
                write_sparse_shard(
                    Path(tmp) / "model.safetensors",
                    "https://example.invalid/shard",
                    too_large,
                )
        self.assertEqual(calls, [(0, 7)])


    def test_untied_inventory_requires_independent_lm_head(self):
        from hf_safetensors_header_preflight import validate_lm_head_inventory

        config = {"tie_word_embeddings": False}
        self.assertTrue(validate_lm_head_inventory(config, {"lm_head.weight": "shard-2"}))

    def test_untied_inventory_rejects_missing_lm_head(self):
        from hf_safetensors_header_preflight import validate_lm_head_inventory

        with self.assertRaisesRegex(RemotePreflightError, "requires an independent"):
            validate_lm_head_inventory({"tie_word_embeddings": False}, {})

    def test_tied_inventory_allows_shared_embedding_without_lm_head_tensor(self):
        from hf_safetensors_header_preflight import validate_lm_head_inventory

        self.assertFalse(validate_lm_head_inventory({"tie_word_embeddings": True}, {}))

    def test_inventory_requires_explicit_tie_boolean(self):
        from hf_safetensors_header_preflight import validate_lm_head_inventory

        with self.assertRaisesRegex(RemotePreflightError, "as a boolean"):
            validate_lm_head_inventory({}, {})


    def test_main_writes_reproducible_json_report(self):
        import json
        from hf_safetensors_header_preflight import main
        from unittest.mock import patch

        report = {"status": "PASS", "revision": "fixture", "shard_count": 1, "tensor_count": 1, "metadata_only": True, "weight_payload_bytes_downloaded": 0}
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "preflight.json"
            with patch("hf_safetensors_header_preflight.audit_repository", return_value=report):
                self.assertEqual(
                    main(["--repo-id", "Qwen/Qwen3-8B", "--output-json", str(output)]),
                    0,
                )
            self.assertEqual(json.loads(output.read_text(encoding="utf-8")), report)


if __name__ == "__main__":
    unittest.main()
