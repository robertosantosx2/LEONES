import sys
import json
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import qwen3_resource_estimate as estimate
from safetensors_metadata_audit import MetadataError, expected_qwen3_shapes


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
        "max_position_embeddings": 4096,
    }


class Qwen3ResourceEstimateTests(unittest.TestCase):
    def test_exact_tiny_q8_layout_and_context_cache(self):
        report = estimate.estimate(tiny_config(), context=512, scale_dtype="fp16")
        self.assertEqual(report["asmbin_estimate"]["embedding_q8_bytes"], 32 * 34)
        self.assertEqual(report["asmbin_estimate"]["layer_matrices_bytes_per_layer"], {
            "q_proj": 32 * 34,
            "k_proj": 32 * 34,
            "v_proj": 32 * 34,
            "o_proj": 32 * 34,
            "gate_proj": 64 * 34,
            "up_proj": 64 * 34,
            "down_proj": 32 * 68,
        })
        self.assertEqual(report["runtime_estimate"]["kv_cache_fp32_bytes"], 131072)
        self.assertTrue(report["q8_kernel"]["compatible_for_all_checked_k"])
        self.assertIsNone(report["exporter_peak_ram_bytes"])

    def test_kv_cache_scales_linearly_with_context(self):
        small = estimate.estimate(tiny_config(), context=512)
        large = estimate.estimate(tiny_config(), context=1024)
        self.assertEqual(
            large["runtime_estimate"]["kv_cache_fp32_bytes"],
            2 * small["runtime_estimate"]["kv_cache_fp32_bytes"],
        )

    def test_fp32_scale_format_is_larger_than_fp16(self):
        fp16 = estimate.estimate(tiny_config(), scale_dtype="fp16")
        fp32 = estimate.estimate(tiny_config(), scale_dtype="fp32")
        self.assertGreater(
            fp32["asmbin_estimate"]["q8_weights_and_norms_bytes"],
            fp16["asmbin_estimate"]["q8_weights_and_norms_bytes"],
        )

    def test_qwen3_4b_static_dimensions_fit_current_q8_limit(self):
        config = tiny_config()
        config.update({
            "hidden_size": 2560, "intermediate_size": 9728,
            "num_hidden_layers": 36, "num_attention_heads": 32,
            "num_key_value_heads": 8, "head_dim": 128,
            "vocab_size": 151936,
        })
        # Qwen3-4B uses head_dim=128 independently of hidden_size / heads.
        report = estimate.estimate(config, context=512)
        self.assertTrue(report["q8_kernel"]["compatible_for_all_checked_k"])
        self.assertEqual(report["architecture"]["num_hidden_layers"], 36)


    def test_official_qwen3_4b_config_is_compatible_with_current_q8_contract(self):
        fixture = Path(__file__).parent / "fixtures" / "qwen3_4b_config.json"
        config = json.loads(fixture.read_text(encoding="utf-8"))
        shapes, warnings = expected_qwen3_shapes(config)
        self.assertEqual(warnings, [])
        self.assertEqual(len(shapes), 398)  # 36 * 11 layer tensors + embedding + final norm
        report = estimate.estimate(config, context=4096, scale_dtype="fp16")
        self.assertTrue(report["q8_kernel"]["compatible_for_all_checked_k"])
        self.assertEqual(report["q8_kernel"]["row_bytes"], {
            "dim": 2720, "q_dim": 4352, "hidden_dim": 10336,
        })
        self.assertEqual(report["architecture"]["head_dim"], 128)
        self.assertNotEqual(
            report["architecture"]["head_dim"],
            report["architecture"]["hidden_size"] // report["architecture"]["num_attention_heads"],
        )
        self.assertGreater(
            report["asmbin_estimate"]["file_size_lower_bound_excluding_token_strings"],
            4_000_000_000,
        )
        self.assertIsNone(report["asmbin_estimate"]["token_string_bytes"])

    def test_rejects_q8_k_above_engine_limit(self):
        config = tiny_config()
        config.update({
            "hidden_size": 5120, "intermediate_size": 17408,
            "num_attention_heads": 40, "num_key_value_heads": 8,
            "head_dim": 128,
        })
        with self.assertRaisesRegex(MetadataError, "exceeds engine Q8_MAX_K"):
            estimate.estimate(config)

    def test_untied_embeddings_account_for_independent_lm_head(self):
        config = tiny_config()
        config["tie_word_embeddings"] = False
        tied = estimate.estimate(tiny_config(), context=512)
        untied = estimate.estimate(config, context=512)
        expected_head = 32 * 34
        self.assertFalse(untied["tied_word_embeddings"])
        self.assertEqual(
            untied["asmbin_estimate"]["independent_lm_head_q8_bytes"],
            expected_head,
        )
        self.assertEqual(
            untied["asmbin_estimate"]["embedding_q8_bytes"],
            tied["asmbin_estimate"]["embedding_q8_bytes"],
        )
        self.assertEqual(
            untied["asmbin_estimate"]["q8_weights_and_norms_bytes"]
            - tied["asmbin_estimate"]["q8_weights_and_norms_bytes"],
            expected_head,
        )
        self.assertEqual(
            untied["runtime_estimate"]["weights_plus_known_buffers_lower_bound_bytes"]
            - tied["runtime_estimate"]["weights_plus_known_buffers_lower_bound_bytes"],
            expected_head,
        )

    def test_qwen3_8b_architecture_has_bounded_untied_head_estimate(self):
        config = tiny_config()
        config.update({
            "hidden_size": 4096, "intermediate_size": 12288,
            "num_hidden_layers": 36, "num_attention_heads": 32,
            "num_key_value_heads": 8, "head_dim": 128,
            "vocab_size": 151936, "tie_word_embeddings": False,
        })
        report = estimate.estimate(config, context=128, scale_dtype="fp16")
        expected_head = 151936 * (4096 + (4096 // 32) * 2)
        self.assertEqual(
            report["asmbin_estimate"]["independent_lm_head_q8_bytes"],
            expected_head,
        )
        self.assertEqual(
            report["asmbin_estimate"]["embedding_q8_bytes"],
            expected_head,
        )
        self.assertFalse(report["tied_word_embeddings"])
        self.assertTrue(report["q8_kernel"]["compatible_for_all_checked_k"])

    def test_missing_tie_word_embeddings_defaults_to_tied_for_compatibility(self):
        config = tiny_config()
        del config["tie_word_embeddings"]
        report = estimate.estimate(config, context=128)
        self.assertTrue(report["tied_word_embeddings"])
        self.assertEqual(report["asmbin_estimate"]["independent_lm_head_q8_bytes"], 0)

    def test_rejects_nonboolean_tie_word_embeddings_declaration(self):
        config = tiny_config()
        config["tie_word_embeddings"] = None
        with self.assertRaisesRegex(MetadataError, "explicit boolean"):
            estimate.estimate(config)

    def test_rejects_context_above_model_limit(self):
        with self.assertRaisesRegex(MetadataError, "exceeds config max_position_embeddings"):
            estimate.estimate(tiny_config(), context=8192)

    def test_rejects_non_qwen3_architecture(self):
        config = tiny_config()
        config["model_type"] = "qwen3_moe"
        with self.assertRaisesRegex(MetadataError, "only dense model_type"):
            estimate.estimate(config)


if __name__ == "__main__":
    unittest.main()
