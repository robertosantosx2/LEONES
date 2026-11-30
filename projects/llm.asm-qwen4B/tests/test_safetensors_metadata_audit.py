import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import safetensors_metadata_audit as audit


def tiny_config():
    return {
        "model_type": "qwen3",
        "architectures": ["Qwen3ForCausalLM"],
        "hidden_size": 32,
        "intermediate_size": 64,
        "num_hidden_layers": 1,
        "num_attention_heads": 1,
        "num_key_value_heads": 1,
        "head_dim": 32,
        "vocab_size": 32,
        "tie_word_embeddings": True,
    }


def tiny_tensors():
    shapes = {
        "model.embed_tokens.weight": [32, 32],
        "model.norm.weight": [32],
        "model.layers.0.input_layernorm.weight": [32],
        "model.layers.0.self_attn.q_norm.weight": [32],
        "model.layers.0.self_attn.k_norm.weight": [32],
        "model.layers.0.post_attention_layernorm.weight": [32],
        "model.layers.0.self_attn.q_proj.weight": [32, 32],
        "model.layers.0.self_attn.k_proj.weight": [32, 32],
        "model.layers.0.self_attn.v_proj.weight": [32, 32],
        "model.layers.0.self_attn.o_proj.weight": [32, 32],
        "model.layers.0.mlp.gate_proj.weight": [64, 32],
        "model.layers.0.mlp.up_proj.weight": [64, 32],
        "model.layers.0.mlp.down_proj.weight": [32, 64],
    }
    return {name: ("F32", shape, b"\0" * (4 * __import__("math").prod(shape)))
            for name, shape in shapes.items()}


def write_shard(path, tensors):
    header = {}
    chunks = []
    cursor = 0
    for name, (dtype, shape, payload) in tensors.items():
        header[name] = {"dtype": dtype, "shape": shape, "data_offsets": [cursor, cursor + len(payload)]}
        chunks.append(payload)
        cursor += len(payload)
    encoded = json.dumps(header, separators=(",", ":")).encode()
    path.write_bytes(struct.pack("<Q", len(encoded)) + encoded + b"".join(chunks))


class SafetensorsMetadataAuditTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        (self.root / "config.json").write_text(json.dumps(tiny_config()))

    def tearDown(self):
        self.tmp.cleanup()

    def test_single_file_qwen3_shape_audit(self):
        write_shard(self.root / "model.safetensors", tiny_tensors())
        report = audit.inspect_model(self.root)
        self.assertTrue(report["metadata_only"])
        self.assertEqual(report["tensor_count"], 13)
        self.assertTrue(report["shape_audit"]["checked"])
        self.assertEqual(report["shape_audit"]["mismatches"], [])
        self.assertEqual(report["shape_audit"]["missing"], [])

    def test_sharded_index_and_exact_tensor_map(self):
        tensors = tiny_tensors()
        names = sorted(tensors)
        first = {name: tensors[name] for name in names[:6]}
        second = {name: tensors[name] for name in names[6:]}
        write_shard(self.root / "model-00001-of-00002.safetensors", first)
        write_shard(self.root / "model-00002-of-00002.safetensors", second)
        weight_map = {
            name: ("model-00001-of-00002.safetensors" if name in first
                   else "model-00002-of-00002.safetensors")
            for name in tensors
        }
        (self.root / "model.safetensors.index.json").write_text(
            json.dumps({"weight_map": weight_map})
        )
        report = audit.inspect_model(self.root)
        self.assertEqual(len(report["shards"]), 2)
        self.assertEqual(report["tensor_count"], len(tensors))
        self.assertEqual(report["shape_audit"]["mismatches"], [])

    def test_rejects_payload_range_outside_file(self):
        header = {"x": {"dtype": "F32", "shape": [1], "data_offsets": [0, 8]}}
        encoded = json.dumps(header).encode()
        (self.root / "model.safetensors").write_bytes(struct.pack("<Q", len(encoded)) + encoded + b"1234")
        with self.assertRaisesRegex(audit.MetadataError, "outside payload"):
            audit.inspect_model(self.root)

    def test_rejects_overlapping_tensor_ranges(self):
        header = {
            "a": {"dtype": "F32", "shape": [1], "data_offsets": [0, 4]},
            "b": {"dtype": "F32", "shape": [1], "data_offsets": [2, 6]},
        }
        encoded = json.dumps(header).encode()
        (self.root / "model.safetensors").write_bytes(struct.pack("<Q", len(encoded)) + encoded + b"123456")
        with self.assertRaisesRegex(audit.MetadataError, "overlapping tensors"):
            audit.inspect_model(self.root)

    def test_accepts_float8_dtype_metadata(self):
        header = {"tensor": {"dtype": "F8_E4M3FN", "shape": [4], "data_offsets": [0, 4]}}
        encoded = json.dumps(header).encode()
        (self.root / "model.safetensors").write_bytes(struct.pack("<Q", len(encoded)) + encoded + b"1234")
        report = audit.inspect_model(self.root)
        self.assertEqual(report["tensor_payload_bytes"], 4)

    def test_rejects_duplicate_json_tensor_keys(self):
        raw = b'{"x":{"dtype":"F32","shape":[1],"data_offsets":[0,4]},"x":{"dtype":"F32","shape":[1],"data_offsets":[0,4]}}'
        (self.root / "model.safetensors").write_bytes(struct.pack("<Q", len(raw)) + raw + b"1234")
        with self.assertRaisesRegex(audit.MetadataError, "duplicate JSON key"):
            audit.inspect_model(self.root)

    def test_rejects_non_string_shard_index_values(self):
        (self.root / "model.safetensors.index.json").write_text(
            json.dumps({"weight_map": {"x": ["not", "a", "path"]}})
        )
        with self.assertRaisesRegex(audit.MetadataError, "map tensor names to shard paths"):
            audit.inspect_model(self.root)

    def test_rejects_shape_dtype_size_mismatch(self):
        header = {"x": {"dtype": "F32", "shape": [2], "data_offsets": [0, 4]}}
        encoded = json.dumps(header).encode()
        (self.root / "model.safetensors").write_bytes(struct.pack("<Q", len(encoded)) + encoded + b"1234")
        with self.assertRaisesRegex(audit.MetadataError, "byte length"):
            audit.inspect_model(self.root)

    def test_rejects_shard_index_missing_tensor(self):
        write_shard(self.root / "model-00001-of-00001.safetensors", tiny_tensors())
        (self.root / "model.safetensors.index.json").write_text(
            json.dumps({"weight_map": {"not.a.tensor": "model-00001-of-00001.safetensors"}})
        )
        with self.assertRaisesRegex(audit.MetadataError, "shard index mismatch"):
            audit.inspect_model(self.root)

    def test_rejects_shard_path_traversal(self):
        (self.root / "model.safetensors.index.json").write_text(
            json.dumps({"weight_map": {"x": "../outside.safetensors"}})
        )
        with self.assertRaisesRegex(audit.MetadataError, "escapes model directory"):
            audit.inspect_model(self.root)

    def test_qwen3_head_dim_is_independent_of_hidden_size_over_heads(self):
        config = tiny_config()
        config.update({
            "hidden_size": 2560, "intermediate_size": 9728,
            "num_hidden_layers": 36, "num_attention_heads": 32,
            "num_key_value_heads": 8, "head_dim": 128, "vocab_size": 151936,
        })
        shapes, warnings = audit.expected_qwen3_shapes(config)
        self.assertEqual(warnings, [])
        self.assertEqual(shapes["model.layers.0.self_attn.q_proj.weight"], [4096, 2560])
        self.assertEqual(shapes["model.layers.0.self_attn.o_proj.weight"], [2560, 4096])

    def test_rejects_pathological_qwen3_layer_count(self):
        config = tiny_config()
        config["num_hidden_layers"] = audit.MAX_QWEN_LAYERS + 1
        (self.root / "config.json").write_text(json.dumps(config))
        write_shard(self.root / "model.safetensors", tiny_tensors())
        with self.assertRaisesRegex(audit.MetadataError, "exceeds audit cap"):
            audit.inspect_model(self.root)

    def test_reports_qwen3_shape_mismatch(self):
        tensors = tiny_tensors()
        tensors["model.layers.0.self_attn.q_proj.weight"] = (
            "F32", [31, 32], b"\0" * (31 * 32 * 4)
        )
        write_shard(self.root / "model.safetensors", tensors)
        report = audit.inspect_model(self.root)
        self.assertEqual(len(report["shape_audit"]["mismatches"]), 1)
        self.assertEqual(
            report["shape_audit"]["mismatches"][0]["tensor"],
            "model.layers.0.self_attn.q_proj.weight",
        )


    def test_untied_checkpoint_requires_independent_lm_head(self):
        config = tiny_config()
        config["tie_word_embeddings"] = False
        (self.root / "config.json").write_text(json.dumps(config))
        write_shard(self.root / "model.safetensors", tiny_tensors())
        report = audit.inspect_model(self.root)
        self.assertTrue(report["shape_audit"]["checked"])
        self.assertIn(
            "lm_head.weight (untied embeddings required)",
            report["shape_audit"]["missing"],
        )

    def test_untied_checkpoint_audits_independent_lm_head_shape(self):
        config = tiny_config()
        config["tie_word_embeddings"] = False
        (self.root / "config.json").write_text(json.dumps(config))
        tensors = tiny_tensors()
        tensors["lm_head.weight"] = ("F32", [32, 32], b"\\0" * (32 * 32 * 4))
        write_shard(self.root / "model.safetensors", tensors)
        report = audit.inspect_model(self.root)
        self.assertTrue(report["shape_audit"]["checked"])
        self.assertEqual(report["shape_audit"]["missing"], [])
        self.assertEqual(report["shape_audit"]["mismatches"], [])

    def test_untied_checkpoint_rejects_wrong_lm_head_shape(self):
        config = tiny_config()
        config["tie_word_embeddings"] = False
        (self.root / "config.json").write_text(json.dumps(config))
        tensors = tiny_tensors()
        tensors["lm_head.weight"] = ("F32", [31, 32], b"\\0" * (31 * 32 * 4))
        write_shard(self.root / "model.safetensors", tensors)
        report = audit.inspect_model(self.root)
        self.assertEqual(
            report["shape_audit"]["mismatches"],
            [{"tensor": "lm_head.weight", "expected": [32, 32], "actual": [31, 32]}],
        )


if __name__ == "__main__":
    unittest.main()
