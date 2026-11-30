from __future__ import annotations

import json
import importlib.util
import os
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch
from pathlib import Path

try:
    import numpy as np
except ImportError:
    np = None

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))

from asmbin_stream_tokenizer import _bytes_to_unicode
from asmbin_validate import validate_file


def write_safetensors(path: Path, tensors: dict[str, np.ndarray]) -> None:
    header = {}
    chunks = []
    cursor = 0
    for name, array in tensors.items():
        raw = np.asarray(array, dtype="<f4").tobytes()
        header[name] = {
            "dtype": "F32",
            "shape": list(array.shape),
            "data_offsets": [cursor, cursor + len(raw)],
        }
        chunks.append(raw)
        cursor += len(raw)
    encoded = json.dumps(header, separators=(",", ":")).encode("utf-8")
    path.write_bytes(struct.pack("<Q", len(encoded)) + encoded + b"".join(chunks))


def tiny_checkpoint(root: Path, *, tied_head: bool = False, untied_head: bool = False) -> None:
    if tied_head and untied_head:
        raise ValueError("fixture cannot have both tied and untied head modes")
    config = {
        "model_type": "qwen3",
        "architectures": ["Qwen3ForCausalLM"],
        "hidden_size": 32,
        "intermediate_size": 64,
        "num_hidden_layers": 1,
        "num_attention_heads": 1,
        "num_key_value_heads": 1,
        "head_dim": 32,
        "vocab_size": 257,
        "tie_word_embeddings": not untied_head,
        "max_position_embeddings": 64,
        "rms_norm_eps": 1e-6,
        "rope_theta": 10000.0,
    }
    (root / "config.json").write_text(json.dumps(config), encoding="utf-8")
    byte_map = _bytes_to_unicode()
    vocab = {byte_map[value]: value for value in range(256)}
    vocab["ab"] = 256
    (root / "tokenizer.json").write_text(json.dumps({
        "model": {"vocab": vocab, "merges": [["a", "b"]]},
        "added_tokens": [],
    }), encoding="utf-8")

    rng = np.random.default_rng(20261129)
    dim, hidden, vocab_size = 32, 64, 257
    tensors = {
        "model.embed_tokens.weight": rng.standard_normal((vocab_size, dim), dtype=np.float32),
        "model.norm.weight": np.ones((dim,), dtype=np.float32),
        "model.layers.0.input_layernorm.weight": np.ones((dim,), dtype=np.float32),
        "model.layers.0.self_attn.q_norm.weight": np.ones((dim,), dtype=np.float32),
        "model.layers.0.self_attn.k_norm.weight": np.ones((dim,), dtype=np.float32),
        "model.layers.0.post_attention_layernorm.weight": np.ones((dim,), dtype=np.float32),
        "model.layers.0.self_attn.q_proj.weight": rng.standard_normal((dim, dim), dtype=np.float32),
        "model.layers.0.self_attn.k_proj.weight": rng.standard_normal((dim, dim), dtype=np.float32),
        "model.layers.0.self_attn.v_proj.weight": rng.standard_normal((dim, dim), dtype=np.float32),
        "model.layers.0.self_attn.o_proj.weight": rng.standard_normal((dim, dim), dtype=np.float32),
        "model.layers.0.mlp.gate_proj.weight": rng.standard_normal((hidden, dim), dtype=np.float32),
        "model.layers.0.mlp.up_proj.weight": rng.standard_normal((hidden, dim), dtype=np.float32),
        "model.layers.0.mlp.down_proj.weight": rng.standard_normal((dim, hidden), dtype=np.float32),
    }
    if tied_head:
        tensors["lm_head.weight"] = tensors["model.embed_tokens.weight"].copy()
    elif untied_head:
        tensors["lm_head.weight"] = rng.standard_normal((vocab_size, dim), dtype=np.float32)
    write_safetensors(root / "model.safetensors", tensors)
    return tensors


class StreamingAsmbinWriterTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if np is None:
            raise unittest.SkipTest("NumPy exporter tests run in upstream CI job")
        import asmbin_stream_writer as writer_module
        cls.writer_module = writer_module
        ExportError, export_model = writer_module.ExportError, writer_module.export_model
        cls.ExportError = ExportError
        cls.export_model = staticmethod(export_model)
        cls.native_validator = os.environ.get("ASMBIN_NATIVE_VALIDATOR")
        cls.upstream_exporter = None
        upstream_dir = os.environ.get("LLM_ASM_UPSTREAM_DIR")
        if upstream_dir:
            exporter_path = Path(upstream_dir) / "scripts" / "export_weights.py"
            spec = importlib.util.spec_from_file_location("pinned_export_weights", exporter_path)
            if spec is None or spec.loader is None:
                raise RuntimeError(f"cannot import pinned exporter at {exporter_path}")
            exporter = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(exporter)
            cls.upstream_exporter = exporter


    def _assert_upstream_layout_parity(self, output: Path, tensors: dict[str, np.ndarray]) -> None:
        exporter = self.upstream_exporter
        if exporter is None:
            self.skipTest("upstream exporter parity runs in upstream CI job")
        raw = output.read_bytes()
        header = struct.unpack_from("<4sIIIIIIIIIffIIIIQQQQQQQ8s", raw, 0)
        self.assertEqual(header[0], b"ASML")
        self.assertEqual(header[1], 2)
        off_tokenizer, off_embed = header[16], header[17]
        off_layers, layer_stride = header[18], header[19]
        off_final_norm, file_size = header[20], header[21]
        self.assertEqual(file_size, len(raw))
        expected_tokenizer = exporter.build_tokenizer_blob(
            str(output.parent / "model" / "tokenizer.json"), 257
        )
        self.assertEqual(raw[off_tokenizer:off_embed], expected_tokenizer)

        expected = exporter.quantize_matrix_q8_0_row_split(
            tensors["model.embed_tokens.weight"], scale_dtype="fp16"
        )
        self.assertEqual(raw[off_embed:off_embed + len(expected)], expected)

        norm_names = (
            "model.layers.0.input_layernorm.weight",
            "model.layers.0.self_attn.q_norm.weight",
            "model.layers.0.self_attn.k_norm.weight",
            "model.layers.0.post_attention_layernorm.weight",
        )
        norm_blob = b"".join(
            np.asarray(tensors[name], dtype="<f4").tobytes() for name in norm_names
        )
        self.assertEqual(raw[off_layers:off_layers + len(norm_blob)], norm_blob)
        cursor = off_layers + len(norm_blob)
        matrix_specs = (
            ("model.layers.0.self_attn.q_proj.weight", (32, 32)),
            ("model.layers.0.self_attn.k_proj.weight", (32, 32)),
            ("model.layers.0.self_attn.v_proj.weight", (32, 32)),
            ("model.layers.0.self_attn.o_proj.weight", (32, 32)),
            ("model.layers.0.mlp.gate_proj.weight", (64, 32)),
            ("model.layers.0.mlp.up_proj.weight", (64, 32)),
            ("model.layers.0.mlp.down_proj.weight", (32, 64)),
        )
        for name, _shape in matrix_specs:
            cursor = (cursor + 63) & ~63
            expected = exporter.quantize_matrix_q8_0_row_split(
                tensors[name], scale_dtype="fp16"
            )
            self.assertEqual(raw[cursor:cursor + len(expected)], expected, name)
            cursor += len(expected)
        layer_end = (cursor + 63) & ~63
        self.assertEqual(layer_end, off_layers + layer_stride)
        final_norm = np.asarray(tensors["model.norm.weight"], dtype="<f4").tobytes()
        self.assertEqual(raw[off_final_norm:off_final_norm + len(final_norm)], final_norm)

    def test_exports_tiny_qwen3_transactionally_and_validates(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "model"
            root.mkdir()
            tensors = tiny_checkpoint(root)
            output = Path(tmp) / "tiny.asmbin"
            report = self.export_model(
                root, output, max_seq_len=32, chunk_rows=7,
                max_rss_gib=1.0, eos_1=1, eos_2=2,
                native_validator=self.native_validator,
            )
            self.assertTrue(output.is_file())
            self.assertTrue(Path(str(output) + ".manifest.json").is_file())
            # Old tied v1/v2 artifacts keep the full 16-byte zero tail.
            self.assertEqual(output.read_bytes()[112:128], b"\\x00" * 16)
            self.assertTrue(validate_file(str(output))["valid"])
            self.assertEqual(report["format"], "ASMBIN v2")
            self.assertEqual(report["tokenizer_check"]["merge_entries"], 1)
            self.assertGreater(report["output"]["bytes"], 8 * 1024 * 1024)
            if self.upstream_exporter is not None:
                self._assert_upstream_layout_parity(output, tensors)

    def test_exports_untied_qwen3_with_streamed_independent_lm_head(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "model"
            root.mkdir()
            tensors = tiny_checkpoint(root, untied_head=True)
            output = Path(tmp) / "untied.asmbin"
            report = self.export_model(
                root, output, max_seq_len=32, chunk_rows=7,
                max_rss_gib=1.0, eos_1=1, eos_2=2,
                native_validator=self.native_validator,
            )
            raw = output.read_bytes()
            header = struct.unpack_from("<4sIIIIIIIIIffIIIIQQQQQQQ8s", raw, 0)
            off_final_norm, off_lm_head = header[20], header[22]
            self.assertFalse(header[15] & 1)
            self.assertGreater(off_lm_head, 0)
            self.assertEqual(off_lm_head, (off_final_norm + 32 * 4 + 63) & ~63)
            expected_bytes = 257 * (32 + (32 // 32) * 2)
            self.assertEqual(report["dimensions"]["lm_head_bytes"], expected_bytes)
            self.assertEqual(report["dimensions"]["off_lm_head"], off_lm_head)
            self.assertEqual(output.stat().st_size, (off_lm_head + expected_bytes + 63) & ~63)
            self.assertTrue(validate_file(str(output))["valid"])
            self.assertTrue(any(raw[off_lm_head:off_lm_head + expected_bytes]))
            if self.upstream_exporter is not None:
                self.skipTest("upstream parity is only defined for tied models until upstream contract lands")

    def test_rejects_untied_checkpoint_without_lm_head(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "model"
            root.mkdir()
            tiny_checkpoint(root)
            config = json.loads((root / "config.json").read_text(encoding="utf-8"))
            config["tie_word_embeddings"] = False
            (root / "config.json").write_text(json.dumps(config), encoding="utf-8")
            with self.assertRaisesRegex(self.ExportError, "shape audit failed"):
                self.export_model(
                    root, Path(tmp) / "missing-head.asmbin", max_seq_len=32,
                    chunk_rows=8, max_rss_gib=1.0, eos_1=1, eos_2=2,
                )

    def test_rss_abort_preserves_existing_destination_and_removes_temp(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "model"
            root.mkdir()
            tiny_checkpoint(root)
            output = Path(tmp) / "existing.asmbin"
            output.write_bytes(b"previous-good-artifact")
            with self.assertRaisesRegex(self.ExportError, "RSS limit exceeded"):
                self.export_model(
                    root, output, max_seq_len=32, chunk_rows=4,
                    max_rss_gib=0.0001, eos_1=1, eos_2=2,
                )
            self.assertEqual(output.read_bytes(), b"previous-good-artifact")
            self.assertFalse(Path(str(output) + ".manifest.json").exists())
            self.assertEqual(list(Path(tmp).glob(".existing.asmbin.tmp.*")), [])

    def test_rejects_mismatched_tied_lm_head(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "model"
            root.mkdir()
            tiny_checkpoint(root, tied_head=True)
            # Replace the optional head with a same-shaped but different tensor.
            from safetensors_stream_reader import SafetensorsStreamReader
            import numpy as np
            # Rebuild a minimal checkpoint with a mismatched tied head.
            tensors = {
                "model.embed_tokens.weight": np.zeros((257, 32), dtype=np.float32),
                "lm_head.weight": np.ones((257, 32), dtype=np.float32),
            }
            # Preserve the remaining required tensors from the existing checkpoint.
            with SafetensorsStreamReader(root) as reader:
                for name, meta in reader.tensors.items():
                    if name in tensors:
                        continue
                    if len(meta["shape"]) == 1:
                        tensors[name] = np.ones(tuple(meta["shape"]), dtype=np.float32)
                    else:
                        tensors[name] = np.zeros(tuple(meta["shape"]), dtype=np.float32)
            write_safetensors(root / "model.safetensors", tensors)
            with self.assertRaisesRegex(self.ExportError, "tied embeddings differ"):
                self.export_model(
                    root, Path(tmp) / "bad.asmbin", max_seq_len=32,
                    chunk_rows=8, max_rss_gib=1.0, eos_1=1, eos_2=2,
                )


    def _existing_output(self, tmp: str) -> tuple[Path, Path]:
        root = Path(tmp) / "model"
        root.mkdir()
        tiny_checkpoint(root)
        output = Path(tmp) / "previous.asmbin"
        output.write_bytes(b"previous-good-artifact")
        return root, output

    def _assert_no_partial_publish(self, output: Path, tmp: str) -> None:
        self.assertEqual(output.read_bytes(), b"previous-good-artifact")
        self.assertFalse(Path(str(output) + ".manifest.json").exists())
        self.assertEqual(list(Path(tmp).glob(".previous.asmbin.tmp.*")), [])

    def test_abort_during_tokenizer_keeps_previous_artifact(self):
        with tempfile.TemporaryDirectory() as tmp:
            root, output = self._existing_output(tmp)

            def partial_tokenizer(stream, *args, **kwargs):
                stream.write(b"partial-tokenizer")
                raise self.ExportError("injected tokenizer abort")

            with patch.object(
                self.writer_module, "write_tokenizer_section",
                side_effect=partial_tokenizer,
            ):
                with self.assertRaisesRegex(self.ExportError, "injected tokenizer abort"):
                    self.export_model(
                        root, output, max_seq_len=32, chunk_rows=64,
                        max_rss_gib=1.0, eos_1=1, eos_2=2,
                    )
            self._assert_no_partial_publish(output, tmp)

    def test_abort_during_embedding_chunk_keeps_previous_artifact(self):
        with tempfile.TemporaryDirectory() as tmp:
            root, output = self._existing_output(tmp)
            original = self.writer_module.quantize_q8_rows_chunk

            def abort_embedding(chunk, scale_dtype="fp16"):
                raise self.ExportError("injected embedding abort")

            self.writer_module.quantize_q8_rows_chunk = abort_embedding
            try:
                with self.assertRaisesRegex(self.ExportError, "injected embedding abort"):
                    self.export_model(
                        root, output, max_seq_len=32, chunk_rows=64,
                        max_rss_gib=1.0, eos_1=1, eos_2=2,
                    )
            finally:
                self.writer_module.quantize_q8_rows_chunk = original
            self._assert_no_partial_publish(output, tmp)

    def test_abort_during_layer_chunk_keeps_previous_artifact(self):
        with tempfile.TemporaryDirectory() as tmp:
            root, output = self._existing_output(tmp)
            original = self.writer_module.quantize_q8_rows_chunk
            calls = {"count": 0}

            def abort_on_first_layer(chunk, scale_dtype="fp16"):
                calls["count"] += 1
                if calls["count"] == 6:
                    raise self.ExportError("injected layer abort")
                return original(chunk, scale_dtype=scale_dtype)

            # Five embedding chunks are emitted at 64 rows; the sixth is q_proj.
            self.writer_module.quantize_q8_rows_chunk = abort_on_first_layer
            try:
                with self.assertRaisesRegex(self.ExportError, "injected layer abort"):
                    self.export_model(
                        root, output, max_seq_len=32, chunk_rows=64,
                        max_rss_gib=1.0, eos_1=1, eos_2=2,
                    )
            finally:
                self.writer_module.quantize_q8_rows_chunk = original
            self.assertEqual(calls["count"], 6)
            self._assert_no_partial_publish(output, tmp)



    def test_exports_fp32_scale_as_asmbin_v1(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "model"
            root.mkdir()
            tiny_checkpoint(root)
            output = Path(tmp) / "tiny-v1.asmbin"
            report = self.export_model(
                root, output, max_seq_len=32, chunk_rows=17,
                scale_dtype="fp32", max_rss_gib=1.0,
                eos_1=1, eos_2=2, native_validator=self.native_validator,
            )
            self.assertTrue(validate_file(str(output))["valid"])
            self.assertEqual(report["format"], "ASMBIN v1")



    def test_rejects_non_finite_matrix_values_without_publishing(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "model"
            root.mkdir()
            tensors = tiny_checkpoint(root)
            tensors["model.layers.0.self_attn.q_proj.weight"][0, 0] = np.nan
            write_safetensors(root / "model.safetensors", tensors)
            output = Path(tmp) / "previous.asmbin"
            output.write_bytes(b"previous-good-artifact")
            with self.assertRaisesRegex(self.ExportError, "non-finite value"):
                self.export_model(
                    root, output, max_seq_len=32, chunk_rows=8,
                    max_rss_gib=1.0, eos_1=1, eos_2=2,
                )
            self._assert_no_partial_publish(output, tmp)



if __name__ == "__main__":
    unittest.main()
