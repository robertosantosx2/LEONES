import unittest

from simulator import Block, ResidencySimulator, run_events


class ResidencySimulatorTests(unittest.TestCase):
    def test_capacity_is_bounded_under_interleaved_bursts_and_churn(self):
        sim = ResidencySimulator(instances=("a", "b"), vram_bytes=20,
                                 host_bytes=30, policy="coordinated_app")
        events = []
        for i in range(80):
            instance = "a" if i % 2 == 0 else "b"
            events.append({"kind": "access", "instance": instance,
                           "block": Block(f"p{i % 9}", 10, prefix="p", generation=i // 9)})
            if i in (18, 39, 59):
                events.append({"kind": "rewrite", "prefix": "p",
                               "generation": i // 9 + 1})
        snap = run_events(sim, events)
        self.assertLessEqual(max(snap["vram_used"].values()), 20)
        self.assertLessEqual(snap["host_used"], 30)
        self.assertGreater(sim.metrics["misses"], 0)

    def test_coordinated_policy_drops_duplicate_before_host_spill(self):
        sim = ResidencySimulator(instances=("a", "b"), vram_bytes=10,
                                 host_bytes=10, policy="coordinated_app")
        shared = Block("shared", 10)
        sim.access("a", shared)
        sim.access("b", shared)
        sim.access("a", Block("new-a", 10))
        self.assertNotIn("shared", sim.host)
        self.assertIn("shared", sim.vram["b"])
        self.assertEqual(sim.metrics["duplicate_drops"], 1)

    def test_rewrite_marks_old_generation_and_app_evicts_it_first(self):
        sim = ResidencySimulator(instances=("a",), vram_bytes=10,
                                 host_bytes=10, policy="coordinated_app")
        old = Block("prefix-old", 10, prefix="session", generation=0)
        newer = Block("prefix-new", 10, prefix="session", generation=1)
        sim.access("a", old)
        sim.access("a", newer)
        self.assertIn("prefix-old", sim.host)
        self.assertEqual(sim.rewrite_prefix("session", 2), 2)
        sim.access("a", Block("other", 10))
        self.assertNotIn("prefix-old", sim.host)
        self.assertIn("prefix-new", sim.host)
        self.assertGreaterEqual(sim.metrics["stale_evictions"], 1)

    def test_cancelled_access_has_no_residency_side_effect(self):
        sim = ResidencySimulator(instances=("a",), vram_bytes=10,
                                 host_bytes=10, policy="lru")
        before = sim.snapshot()
        result = sim.access("a", Block("cancel-me", 10), cancelled=True)
        after = sim.snapshot()
        self.assertEqual(result, "cancelled")
        self.assertEqual(before["vram"], after["vram"])
        self.assertEqual(before["host"], after["host"])
        self.assertEqual(after["metrics"]["cancelled"], 1)

    def test_oversize_block_is_rejected_without_eviction(self):
        sim = ResidencySimulator(instances=("a",), vram_bytes=10,
                                 host_bytes=10, policy="coordinated_app")
        sim.access("a", Block("resident", 10))
        before = sim.snapshot()
        self.assertEqual(sim.access("a", Block("too-big", 11)), "oversize")
        after = sim.snapshot()
        self.assertEqual(before["vram"], after["vram"])
        self.assertEqual(before["host"], after["host"])
        self.assertEqual(after["metrics"]["oversize"], 1)


if __name__ == "__main__":
    unittest.main()
