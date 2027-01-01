"""Unit tests for firmware/tools/soak_test.py (stdlib unittest)."""

from __future__ import annotations

import json
import pathlib
import sys
import tempfile
import unittest

TOOLS_DIR = pathlib.Path(__file__).resolve().parents[2] / "tools"
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

import soak_test  # noqa: E402


def _clean_24h_log() -> list[str]:
    return [
        "[2026-12-27T00:00:00.000Z] I (100) sysinfo: PackCheck cart firmware",
        "[2026-12-27T00:00:00.010Z] I (110) sysinfo: Version     : 0.15.3",
        "[2026-12-27T00:00:00.020Z] I (120) sysinfo: ESP-IDF     : v6.1.1",
        "[2026-12-27T00:00:00.030Z] I (130) sysinfo: Chip        : ESP32-S3 rev 0.2, 2 cores",
        "[2026-12-27T00:00:00.040Z] I (140) sysinfo: Flash       : 16 MB",
        "[2026-12-27T00:00:00.050Z] I (150) sysinfo: PSRAM       : 8 MB",
        "[2026-12-27T00:00:00.060Z] I (160) sysinfo: Last reset  : POWER_ON",
        "[2026-12-27T00:00:05.000Z] I (5000) mqtt: CONNECTED to broker.example:8883 as \"h1-CRT01\" (connects=1 disconnects=0 queued=0)",
        "[2026-12-27T00:00:06.500Z] I (6500) mqtt: TX {\"taskStatus\":\"IDLE\",\"occupancy\":\"EMPTY\",\"motion\":\"STATIONARY\",\"floor\":1,\"battery\":-1,\"fault\":\"NONE\",\"fw\":\"0.15.3\",\"rssi\":-58,\"up\":6}",
        "[2026-12-27T00:01:00.000Z] I (60000) heartbeat: #1 up 60s | RAM 192 KB (min 180 KB, max 110 KB) | PSRAM 7850 KB | MQTT CONNECTED c=1 d=0 q=0 ef=0 dr=0",
        "[2026-12-27T12:00:00.000Z] W (43200000) mqtt: DISCONNECTED: reconnecting in 5 s (disconnects=1)",
        "[2026-12-27T12:00:02.000Z] I (43202000) mqtt: Offline: kept WAITING_FOR_ACCEPT (1 queued)",
        "[2026-12-27T12:00:08.000Z] I (43208000) mqtt: CONNECTED to broker.example:8883 as \"h1-CRT01\" (connects=2 disconnects=1 queued=1)",
        "[2026-12-27T12:00:09.500Z] I (43209500) mqtt: Sending 1 event(s) from while offline",
        "[2026-12-27T12:00:09.510Z] I (43209510) mqtt: TX {\"taskStatus\":\"WAITING_FOR_ACCEPT\",\"taskId\":\"T-10\",\"occupancy\":\"EMPTY\",\"motion\":\"STATIONARY\",\"floor\":1,\"battery\":-1,\"fault\":\"NONE\",\"ago\":7}",
        "[2026-12-27T12:00:09.520Z] I (43209520) mqtt: TX {\"taskStatus\":\"WAITING_FOR_ACCEPT\",\"taskId\":\"T-10\",\"occupancy\":\"EMPTY\",\"motion\":\"STATIONARY\",\"floor\":1,\"battery\":-1,\"fault\":\"NONE\",\"fw\":\"0.15.3\",\"rssi\":-59,\"up\":43209}",
        "[2026-12-27T18:00:00.000Z] W (64800000) mqtt: Wi-Fi down: MQTT paused",
        "[2026-12-27T18:02:00.000Z] I (64920000) mqtt: CONNECTED to broker.example:8883 as \"h1-CRT01\" (connects=3 disconnects=2 queued=0)",
        "[2026-12-27T18:02:01.500Z] I (64921500) mqtt: TX {\"taskStatus\":\"IDLE\",\"occupancy\":\"EMPTY\",\"motion\":\"STATIONARY\",\"floor\":1,\"battery\":-1,\"fault\":\"NONE\",\"fw\":\"0.15.3\",\"rssi\":-60,\"up\":64921}",
        "[2026-12-28T00:01:00.000Z] I (86460000) heartbeat: #1441 up 86460s | RAM 191 KB (min 179 KB, max 108 KB) | PSRAM 7850 KB | MQTT CONNECTED c=3 d=2 q=0 ef=0 dr=0",
    ]


class SoakAnalyzerTests(unittest.TestCase):
    def test_clean_24h_log_passes_all_checks(self) -> None:
        report = soak_test.analyze_log_lines(_clean_24h_log(), target_hours=24.0)
        self.assertEqual(report["overall"], "PASS")
        self.assertEqual(report["device"]["firmware_version"], "0.15.3")
        self.assertEqual(report["mqtt"]["connects"], 3)
        self.assertEqual(report["mqtt"]["broker_disconnects"], 1)
        self.assertEqual(report["mqtt"]["wifi_pauses"], 1)
        self.assertEqual(report["mqtt"]["offline_kept"], 1)
        self.assertEqual(report["mqtt"]["offline_flushes"], 1)

    def test_short_log_is_inconclusive_never_false_pass(self) -> None:
        lines = [
            "[2026-12-27T00:00:00.000Z] I (100) sysinfo: PackCheck cart firmware",
            "[2026-12-27T00:00:00.010Z] I (110) sysinfo: Version     : 0.15.3",
            "[2026-12-27T00:00:00.060Z] I (160) sysinfo: Last reset  : POWER_ON",
            "[2026-12-27T00:00:10.000Z] I (10000) heartbeat: #1 up 10s | RAM 192 KB (min 180 KB) | PSRAM 7850 KB",
            "[2026-12-27T00:02:00.000Z] I (120000) heartbeat: #3 up 120s | RAM 192 KB (min 180 KB) | PSRAM 7850 KB",
        ]
        report = soak_test.analyze_log_lines(lines, target_hours=24.0)
        self.assertEqual(report["overall"], "INCONCLUSIVE")
        self.assertEqual(report["checks"]["duration_target"]["status"], "INCONCLUSIVE")
        self.assertEqual(report["checks"]["mqtt_recovery"]["status"], "INCONCLUSIVE")

    def test_watchdog_reset_fails(self) -> None:
        lines = _clean_24h_log()
        lines.append("[2026-12-27T18:00:00.000Z] I (100) sysinfo: PackCheck cart firmware")
        lines.append("[2026-12-27T18:00:00.050Z] I (150) sysinfo: Last reset  : TASK_WATCHDOG")
        report = soak_test.analyze_log_lines(lines, target_hours=24.0)
        self.assertEqual(report["overall"], "FAIL")
        self.assertEqual(report["checks"]["no_unexpected_resets"]["status"], "FAIL")

    def test_sustained_heap_leak_fails(self) -> None:
        lines = [
            "[2026-12-27T00:00:00.000Z] I (100) sysinfo: PackCheck cart firmware",
            "[2026-12-27T00:00:00.060Z] I (160) sysinfo: Last reset  : POWER_ON",
            "[2026-12-27T00:01:00.000Z] I (60000) heartbeat: #1 up 60s | RAM 192 KB (min 190 KB) | PSRAM 7850 KB",
            "[2026-12-27T06:01:00.000Z] I (21660000) heartbeat: #361 up 21660s | RAM 180 KB (min 179 KB) | PSRAM 7850 KB",
            "[2026-12-27T12:01:00.000Z] I (43260000) heartbeat: #721 up 43260s | RAM 168 KB (min 167 KB) | PSRAM 7850 KB",
        ]
        report = soak_test.analyze_log_lines(lines, target_hours=24.0)
        self.assertEqual(report["checks"]["heap_stability"]["status"], "FAIL")
        self.assertEqual(report["overall"], "FAIL")

    def test_disconnect_without_reconnect_fails(self) -> None:
        lines = [
            "[2026-12-27T00:00:00.000Z] I (100) sysinfo: PackCheck cart firmware",
            "[2026-12-27T00:00:00.060Z] I (160) sysinfo: Last reset  : POWER_ON",
            "[2026-12-27T00:00:05.000Z] I (5000) mqtt: CONNECTED to broker.example:8883 as \"h1-CRT01\"",
            "[2026-12-27T00:00:07.000Z] I (7000) mqtt: TX {\"taskStatus\":\"IDLE\",\"fw\":\"0.15.3\",\"up\":7}",
            "[2026-12-27T00:05:00.000Z] W (300000) mqtt: DISCONNECTED: reconnecting in 5 s",
        ]
        report = soak_test.analyze_log_lines(lines, target_hours=24.0)
        self.assertEqual(report["checks"]["mqtt_recovery"]["status"], "FAIL")

    def test_disconnect_before_hello_fails_status_continuity(self) -> None:
        for loss_line in (
            "[2026-12-27T00:00:06.000Z] W (6000) mqtt: DISCONNECTED: reconnecting in 5 s",
            "[2026-12-27T00:00:06.000Z] W (6000) mqtt: Wi-Fi down: MQTT paused",
        ):
            with self.subTest(loss_line=loss_line):
                lines = [
                    "[2026-12-27T00:00:00.000Z] I (100) sysinfo: PackCheck cart firmware",
                    "[2026-12-27T00:00:00.060Z] I (160) sysinfo: Last reset  : POWER_ON",
                    "[2026-12-27T00:00:05.000Z] I (5000) mqtt: CONNECTED to broker.example:8883 as \"h1-CRT01\"",
                    loss_line,
                ]
                report = soak_test.analyze_log_lines(lines, target_hours=24.0)
                self.assertEqual(report["mqtt"]["missing_hellos"], 1)
                self.assertEqual(report["checks"]["status_continuity"]["status"], "FAIL")

    def test_secret_redaction_strips_credentials(self) -> None:
        password = "fixture" + "-password"
        token = "fixture" + "-token"
        jwt = "eyJ.header.payload"
        raw = (
            'MQTT ' + "pass" + f'word="{password}" token={token} '
            f'Authorization: Bearer {jwt} '
            'url=mqtts://cart-h1-01:supersecret@broker.example:8883 '
            'signing_key=abc123 host=broker.example'
        )
        redacted = soak_test.redact_secrets(raw)
        self.assertNotIn(password, redacted)
        self.assertNotIn(token, redacted)
        self.assertNotIn(jwt, redacted)
        self.assertNotIn("supersecret", redacted)
        self.assertNotIn("abc123", redacted)
        self.assertIn("broker.example", redacted)
        self.assertEqual(soak_test.find_unredacted_secrets(redacted), [])

    def test_secret_redaction_strips_pem_private_key(self) -> None:
        pem = (
            "-----BEGIN RSA PRIVATE KEY-----\n"
            "MIIEowIBAAKCAQEAtestkeymaterial\n"
            "-----END RSA PRIVATE KEY-----"
        )
        redacted = soak_test.redact_secrets(pem)
        self.assertNotIn("testkeymaterial", redacted)
        self.assertEqual(soak_test.find_unredacted_secrets(redacted), [])

    def test_psram_and_largest_block_degradation_fail(self) -> None:
        psram_lines = [
            "[2026-12-27T00:00:00.000Z] I (100) sysinfo: PackCheck cart firmware",
            "[2026-12-27T00:00:00.060Z] I (160) sysinfo: Last reset  : POWER_ON",
            "[2026-12-27T00:01:00.000Z] I (60000) heartbeat: #1 up 60s | RAM 192 KB (min 185 KB, max 110 KB) | PSRAM 7850 KB",
            "[2026-12-27T12:01:00.000Z] I (43260000) heartbeat: #721 up 43260s | RAM 192 KB (min 185 KB, max 110 KB) | PSRAM 7700 KB",
        ]
        self.assertEqual(
            soak_test.analyze_log_lines(psram_lines, target_hours=24.0)["checks"]["heap_stability"]["status"],
            "FAIL",
        )

        frag_lines = [
            "[2026-12-27T00:00:00.000Z] I (100) sysinfo: PackCheck cart firmware",
            "[2026-12-27T00:00:00.060Z] I (160) sysinfo: Last reset  : POWER_ON",
            "[2026-12-27T00:01:00.000Z] I (60000) heartbeat: #1 up 60s | RAM 192 KB (min 185 KB, max 110 KB) | PSRAM 7850 KB",
            "[2026-12-27T12:01:00.000Z] I (43260000) heartbeat: #721 up 43260s | RAM 192 KB (min 185 KB, max 80 KB) | PSRAM 7850 KB",
        ]
        self.assertEqual(
            soak_test.analyze_log_lines(frag_lines, target_hours=24.0)["checks"]["heap_stability"]["status"],
            "FAIL",
        )

    def test_requires_both_broker_and_wifi_outage_for_mqtt_recovery_pass(self) -> None:
        broker_only = [
            line for line in _clean_24h_log() if "Wi-Fi down" not in line
        ]
        report = soak_test.analyze_log_lines(broker_only, target_hours=24.0)
        self.assertEqual(report["checks"]["mqtt_recovery"]["status"], "INCONCLUSIVE")
        self.assertEqual(report["overall"], "INCONCLUSIVE")


class SoakArtifactVerificationTests(unittest.TestCase):
    def _write_valid_bundle(self, root: pathlib.Path, *, physical: bool = True) -> None:
        log_lines = _clean_24h_log()
        (root / "soak.log").write_text("\n".join(log_lines) + "\n", encoding="utf-8")
        report = soak_test.analyze_log_lines(log_lines, target_hours=24.0, source="hardware_capture")
        (root / "summary.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        (root / "summary.md").write_text(soak_test.format_markdown_report(report), encoding="utf-8")
        meta = {
            "firmware_version": "0.15.3",
            "git_commit_sha": "abcdef1234567890",
            "hardware": "ESP32-S3 N16R8",
            "board_revision": "rev-1.0",
            "cart_id": "CRT-SOAK-01",
            "hotel_id": "1",
            "broker_host": "staging-broker.example",
            "power_mode": "auto",
            "attached_hardware": "VL53L0X x2, MPU6050, MAX17048, ILI9341",
            "environment": "22C indoor bench",
            "physical_hardware": physical,
            "credentials_recorded": False,
        }
        (root / "metadata.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")

    def test_valid_hardware_bundle_passes_verification(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            self._write_valid_bundle(root, physical=True)
            ok, errors = soak_test.verify_artifact_dir(root, min_hours=24.0)
            self.assertTrue(ok, errors)

    def test_host_simulation_bundle_rejected_as_release_evidence(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            self._write_valid_bundle(root, physical=False)
            ok, errors = soak_test.verify_artifact_dir(root, min_hours=24.0)
            self.assertFalse(ok)
            self.assertTrue(any("physical_hardware" in e for e in errors))

    def test_unredacted_secret_rejected_by_artifact_verification(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            self._write_valid_bundle(root, physical=True)
            with (root / "soak.log").open("a", encoding="utf-8") as fh:
                fh.write("Authorization: Bearer leaked.jwt.value\n")
            ok, errors = soak_test.verify_artifact_dir(root, min_hours=24.0)
            self.assertFalse(ok)
            self.assertTrue(any("bearer_token" in e for e in errors))


class SoakSimulationTests(unittest.TestCase):
    def test_fixed_72h_simulation_recovers_all_tasks_and_passes(self) -> None:
        report = soak_test.run_simulation(hours=72.0, fixed_behavior=True)
        self.assertEqual(report["overall"], "PASS")
        self.assertEqual(report["simulation"]["missing_task_ids"], [])
        self.assertEqual(report["simulation"]["missing_events"], [])
        self.assertEqual(report["simulation"]["remaining_queue"], 0)
        self.assertEqual(report["mqtt"]["dropped_oldest"], 0)
        self.assertGreater(report["mqtt"]["disconnects"], 50)
        self.assertGreater(report["mqtt"]["enqueue_failures"], 50)

    def test_legacy_buggy_simulation_loses_events_on_enqueue_failure(self) -> None:
        report = soak_test.run_simulation(hours=6.0, fixed_behavior=False)
        self.assertGreater(len(report["simulation"]["missing_events"]), 0)


if __name__ == "__main__":
    unittest.main(verbosity=2)
