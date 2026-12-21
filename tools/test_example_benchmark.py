import argparse
import unittest
import sys
from tempfile import TemporaryDirectory
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from example_benchmark import (
    DEFAULT_ICOUNT, Metric, Result, build_qemu_cmd, check_prerequisites,
    parse_metrics, render_report, update_readme,
)


class ExampleBenchmarkTests(unittest.TestCase):
    def test_parse_metrics_requires_both_sampled_results(self):
        output = "\n".join([
            "RTOSBENCH os=KokoOS metric=queue_pingpong_roundtrip "
            "median_cycles=100 p95_cycles=120 samples=64",
            "RTOSBENCH os=KokoOS metric=mutex_lock_unlock "
            "median_cycles=10 p95_cycles=12 samples=64",
        ])

        metrics = parse_metrics(output, "KokoOS")

        self.assertEqual(metrics["queue_pingpong_roundtrip"], Metric(100, 120))
        self.assertEqual(metrics["mutex_lock_unlock"], Metric(10, 12))

    def test_rejects_incomplete_or_wrong_sample_counts(self):
        with self.assertRaisesRegex(RuntimeError, "missing benchmark metrics"):
            parse_metrics(
                "RTOSBENCH os=KokoOS metric=mutex_lock_unlock "
                "median_cycles=10 p95_cycles=12 samples=64",
                "KokoOS",
            )

        with self.assertRaisesRegex(RuntimeError, "expected 64"):
            parse_metrics(
                "RTOSBENCH os=KokoOS metric=mutex_lock_unlock "
                "median_cycles=10 p95_cycles=12 samples=63",
                "KokoOS",
            )

    def test_report_distinguishes_flash_load_from_static_sram(self):
        metrics = {
            "queue_pingpong_roundtrip": Metric(100, 120),
            "mutex_lock_unlock": Metric(10, 12),
        }
        report = render_report(
            [Result("KokoOS", 1000, 20, 200, 1024, metrics)],
            {"QEMU": "test"},
        )

        self.assertIn("| KokoOS | 1,000 | 20 | 200 | 1,020 | 220 | 1,024 |", report)
        self.assertIn("emulator-specific", report)

    def test_report_bolds_lowest_score_per_column(self):
        report = render_report(
            [
                Result("KokoOS", 1000, 20, 200, 1020, {
                    "queue_pingpong_roundtrip": Metric(100, 150),
                    "mutex_lock_unlock": Metric(20, 25),
                }),
                Result("FreeRTOS", 2000, 10, 300, 2010, {
                    "queue_pingpong_roundtrip": Metric(120, 140),
                    "mutex_lock_unlock": Metric(15, 25),
                }),
            ],
            {"QEMU": "test"},
        )

        self.assertIn(
            "| KokoOS | **1,000** | 20 | **200** | **1,020** | **220** | **1,020** | **100** / 150 | 20 / **25** |",
            report,
        )
        self.assertIn(
            "| FreeRTOS | 2,000 | **10** | 300 | 2,010 | 310 | 2,010 | 120 / **140** | **15** / **25** |",
            report,
        )

    def test_readme_update_replaces_only_the_marked_block_and_preserves_crlf(self):
        with TemporaryDirectory() as temp_dir:
            readme = Path(temp_dir) / "README.md"
            readme.write_bytes(
                b"before\r\n<!-- RTOS_BENCHMARK_RESULTS_START -->\r\n"
                b"pending\r\n<!-- RTOS_BENCHMARK_RESULTS_END -->\r\nafter\r\n"
            )

            update_readme(readme, "### Results\n\n| RTOS |\n|---|\n| KokoOS |")

            updated = readme.read_bytes()
            self.assertIn(b"before\r\n", updated)
            self.assertIn(b"### Results\r\n\r\n| RTOS |\r\n|---|\r\n| KokoOS |", updated)
            self.assertIn(b"<!-- RTOS_BENCHMARK_RESULTS_END -->\r\nafter\r\n", updated)
            self.assertNotIn(b"pending", updated)

    def test_check_prerequisites_reports_all_missing_items(self):
        args = argparse.Namespace(
            qemu="nonexistent-qemu-tool",
            arm_prefix="nonexistent-arm-prefix-",
            freertos_kernel_path=None,
            zephyr_base=None,
        )
        with self.assertRaises(RuntimeError) as ctx:
            check_prerequisites(args)

        message = str(ctx.exception)
        self.assertIn("nonexistent-qemu-tool", message)
        self.assertIn("nonexistent-arm-prefix-gcc", message)
        self.assertIn("nonexistent-arm-prefix-size", message)
        self.assertIn("nonexistent-arm-prefix-objcopy", message)
        self.assertIn("FREERTOS_KERNEL_PATH (unset)", message)
        self.assertIn("ZEPHYR_BASE (unset)", message)

    def test_build_qemu_cmd_includes_deterministic_icount_by_default(self):
        cmd = build_qemu_cmd("qemu-system-arm", Path("os.elf"))
        idx = cmd.index("-icount")
        self.assertEqual(cmd[idx + 1], DEFAULT_ICOUNT)
        self.assertEqual(cmd[-2:], ["-kernel", "os.elf"])

        cmd_no_icount = build_qemu_cmd("qemu-system-arm", Path("os.elf"), icount=None)
        self.assertNotIn("-icount", cmd_no_icount)

        cmd_custom = build_qemu_cmd("qemu-system-arm", Path("os.elf"), icount="shift=1,align=off")
        idx = cmd_custom.index("-icount")
        self.assertEqual(cmd_custom[idx + 1], "shift=1,align=off")


if __name__ == "__main__":
    unittest.main()
