import importlib.util
import os
import sys
import unittest
from pathlib import Path


class StreamingQuantizerParityTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        upstream_dir = os.environ.get("LLM_ASM_UPSTREAM_DIR")
        if not upstream_dir:
            raise unittest.SkipTest("LLM_ASM_UPSTREAM_DIR not set; parity runs in upstream CI job")
        try:
            import numpy as np
        except ImportError as exc:
            raise unittest.SkipTest(f"NumPy unavailable: {exc}")
        tools = Path(__file__).resolve().parents[1] / "tools"
        sys.path.insert(0, str(tools))
        import q8_stream_quantize as streaming
        exporter_path = Path(upstream_dir) / "scripts" / "export_weights.py"
        spec = importlib.util.spec_from_file_location("pinned_export_weights", exporter_path)
        if spec is None or spec.loader is None:
            raise RuntimeError(f"cannot import pinned exporter at {exporter_path}")
        exporter = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(exporter)
        cls.np = np
        cls.streaming = streaming
        cls.exporter = exporter

    def test_chunk_quantizer_matches_upstream_fp16_and_fp32(self):
        np = self.np
        rng = np.random.default_rng(20261128)
        matrix = rng.standard_normal((19, 96), dtype=np.float32)
        matrix[0, :] = 0.0
        matrix[1, :32] = np.linspace(-3.0, 3.0, 32, dtype=np.float32)
        for scale_dtype in ("fp16", "fp32"):
            with self.subTest(scale_dtype=scale_dtype):
                expected = self.exporter.quantize_matrix_q8_0_row_split(matrix, scale_dtype)
                actual = self.streaming.quantize_q8_rows_chunk(matrix, scale_dtype)
                self.assertEqual(actual, expected)

    def test_concatenated_row_chunks_match_whole_matrix_export(self):
        np = self.np
        rng = np.random.default_rng(77)
        matrix = rng.standard_normal((37, 128), dtype=np.float32)
        for scale_dtype in ("fp16", "fp32"):
            expected = self.exporter.quantize_matrix_q8_0_row_split(matrix, scale_dtype)
            chunks = [
                self.streaming.quantize_q8_rows_chunk(matrix[start:start + 6], scale_dtype)
                for start in range(0, matrix.shape[0], 6)
            ]
            self.assertEqual(b"".join(chunks), expected)

    def test_rejects_invalid_chunk_shapes_and_k(self):
        np = self.np
        with self.assertRaisesRegex(ValueError, "2D"):
            self.streaming.quantize_q8_rows_chunk(np.zeros(32, dtype=np.float32))
        with self.assertRaisesRegex(ValueError, "multiple of 32"):
            self.streaming.quantize_q8_rows_chunk(np.zeros((2, 33), dtype=np.float32))
        with self.assertRaisesRegex(ValueError, "Q8_MAX_K"):
            self.streaming.quantize_q8_rows_chunk(np.zeros((1, 16384 + 32), dtype=np.float32))


if __name__ == "__main__":
    unittest.main()
