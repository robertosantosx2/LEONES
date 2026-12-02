import json
import os
import struct
import tempfile
import unittest
from pathlib import Path


def write_safetensors(path, tensors):
    header = {}
    chunks = []
    cursor = 0
    for name, (dtype, shape, payload) in tensors.items():
        header[name] = {
            "dtype": dtype, "shape": list(shape),
            "data_offsets": [cursor, cursor + len(payload)],
        }
        chunks.append(payload)
        cursor += len(payload)
    encoded = json.dumps(header, separators=(",", ":")).encode()
    path.write_bytes(struct.pack("<Q", len(encoded)) + encoded + b"".join(chunks))


class SafetensorsStreamReaderTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not os.environ.get("LLM_ASM_RUN_NUMPY_TESTS"):
            raise unittest.SkipTest("NumPy stream tests run in upstream CI job")
        try:
            import numpy as np
        except ImportError as exc:
            raise unittest.SkipTest(f"NumPy unavailable: {exc}")
        import sys
        sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
        import safetensors_stream_reader as reader
        cls.np = np
        cls.reader = reader

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        (self.root / "config.json").write_text(json.dumps({"model_type": "fixture"}))

    def tearDown(self):
        self.tmp.cleanup()

    def test_row_chunks_decode_f32_f16_and_bf16(self):
        np = self.np
        source = np.arange(35 * 8, dtype=np.float32).reshape(35, 8) / 7.0
        bf16 = (source.view(np.uint32) >> 16).astype("<u2")
        tensors = {
            "f32": ("F32", source.shape, source.astype("<f4").tobytes()),
            "f16": ("F16", source.shape, source.astype("<f2").tobytes()),
            "bf16": ("BF16", source.shape, bf16.tobytes()),
        }
        write_safetensors(self.root / "model.safetensors", tensors)
        with self.reader.SafetensorsStreamReader(self.root) as stream:
            for name, (dtype, _, _) in tensors.items():
                chunks = []
                for chunk in stream.iter_rows(name, chunk_rows=7):
                    self.assertLessEqual(chunk.shape[0], 7)
                    chunks.append(chunk.copy())
                    del chunk
                actual = np.concatenate(chunks, axis=0)
                if dtype == "F32":
                    expected = source
                elif dtype == "F16":
                    expected = source.astype(np.float16).astype(np.float32)
                else:
                    expected = (bf16.astype(np.uint32) << 16).view(np.float32)
                np.testing.assert_array_equal(actual, expected)

    def test_sharded_index_and_vector_reader(self):
        np = self.np
        matrix = np.arange(24, dtype=np.float32).reshape(6, 4)
        vector = np.array([1.0, 0.5, -2.0], dtype=np.float32)
        write_safetensors(
            self.root / "model-00001-of-00002.safetensors",
            {"matrix": ("F32", matrix.shape, matrix.astype("<f4").tobytes())},
        )
        write_safetensors(
            self.root / "model-00002-of-00002.safetensors",
            {"norm": ("F32", vector.shape, vector.astype("<f4").tobytes())},
        )
        (self.root / "model.safetensors.index.json").write_text(json.dumps({
            "weight_map": {
                "matrix": "model-00001-of-00002.safetensors",
                "norm": "model-00002-of-00002.safetensors",
            }
        }))
        with self.reader.SafetensorsStreamReader(self.root) as stream:
            chunks = []
            for chunk in stream.iter_rows("matrix", chunk_rows=2):
                chunks.append(chunk.copy())
                del chunk
            np.testing.assert_array_equal(np.concatenate(chunks), matrix)
            np.testing.assert_array_equal(stream.read_vector_f32("norm"), vector)

    def test_rejects_non_matrix_row_iteration(self):
        vector = self.np.array([1.0, 2.0], dtype="<f4")
        write_safetensors(
            self.root / "model.safetensors",
            {"norm": ("F32", vector.shape, vector.tobytes())},
        )
        with self.reader.SafetensorsStreamReader(self.root) as stream:
            with self.assertRaisesRegex(self.reader.MetadataError, "rank-2"):
                list(stream.iter_rows("norm", chunk_rows=1))


    def test_release_tensor_unmaps_completed_shard(self):
        np = self.np
        matrix = np.arange(32, dtype=np.float32).reshape(4, 8)
        write_safetensors(
            self.root / "model.safetensors",
            {"matrix": ("F32", matrix.shape, matrix.astype("<f4").tobytes())},
        )
        with self.reader.SafetensorsStreamReader(self.root) as stream:
            rows = stream.iter_rows("matrix", chunk_rows=2)
            chunk = next(rows)
            np.testing.assert_array_equal(chunk, matrix[:2])
            del chunk
            rows.close()
            stream.release_tensor("matrix")
            self.assertEqual(stream._maps, {})
            self.assertEqual(stream._files, {})



    def test_release_defers_unmap_while_caller_holds_f32_view(self):
        np = self.np
        matrix = np.arange(32, dtype=np.float32).reshape(4, 8)
        write_safetensors(
            self.root / "model.safetensors",
            {"matrix": ("F32", matrix.shape, matrix.astype("<f4").tobytes())},
        )
        with self.reader.SafetensorsStreamReader(self.root) as stream:
            rows = stream.iter_rows("matrix", chunk_rows=2)
            chunk = next(rows)
            rows.close()
            stream.release_tensor("matrix")
            np.testing.assert_array_equal(chunk, matrix[:2])
            self.assertEqual(stream._maps, {})
            self.assertEqual(stream._files, {})
            del chunk



if __name__ == "__main__":
    unittest.main()
