#!/usr/bin/env python3
"""PackCheck ESP32-S3 firmware soak-test capture, analyzer, and host simulator.

Standard-library only (Python 3.10+). Supports three subcommands:
  capture   Timestamp serial/stdin/file logs with redacted test metadata.
  analyze   Evaluate a captured firmware log against soak-test pass/fail rules.
  simulate  Run a host-side simulation of mqtt_link recovery over 24-72+
            simulated hours (clearly labeled as NOT physical hardware evidence).
"""

from __future__ import annotations

import argparse
import collections
import dataclasses
import datetime as dt
import json
import pathlib
import re
import subprocess
import sys
import time
from typing import Any, Deque, Iterable, List, Optional, Sequence, Tuple

ANSI_RE = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")
TIMESTAMP_PREFIX_RE = re.compile(
    r"^\[(?P<ts>\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}(?:\.\d+)?Z)\]\s*(?P<body>.*)$"
)
PEM_PRIVATE_KEY_RE = re.compile(
    r"-----BEGIN [A-Z0-9 ]*PRIVATE KEY-----.*?-----END [A-Z0-9 ]*PRIVATE KEY-----",
    re.DOTALL,
)
AUTH_BEARER_RE = re.compile(
    r"(?i)(\"?authorization\"?\s*[:=]\s*\"?\s*bearer\s+)([^\s\",;]+)"
)
URL_CREDENTIALS_RE = re.compile(
    r"([a-zA-Z][a-zA-Z0-9+.-]*://)([^/\s:@]+):([^/\s@]+)@"
)
SECRET_KV_RE = re.compile(
    r"(?i)(\"?(?:password|pass|passwd|secret|token|authorization|"
    r"api_key|apikey|access_key|private_key|signing_key|jwt)\"?\s*[:=]\s*)"
    r"(\"[^\"]*\"|'[^']*'|[^\s,;]+)"
)
REQUIRED_ARTIFACT_FILES = (
    "soak.log",
    "metadata.json",
    "summary.json",
    "summary.md",
)
REQUIRED_METADATA_FIELDS = (
    "firmware_version",
    "git_commit_sha",
    "hardware",
    "board_revision",
    "cart_id",
    "hotel_id",
    "broker_host",
    "power_mode",
    "attached_hardware",
    "environment",
)
BOOT_VERSION_RE = re.compile(r"Version\s*:\s*(\S+)")
BOOT_IDF_RE = re.compile(r"ESP-IDF\s*:\s*(\S+)")
BOOT_CHIP_RE = re.compile(r"Chip\s*:\s*(.+?)\s*$")
BOOT_FLASH_RE = re.compile(r"Flash\s*:\s*(\d+)\s*MB")
BOOT_PSRAM_RE = re.compile(r"PSRAM\s*:\s*(\d+)\s*MB")
BOOT_RESET_RE = re.compile(r"Last reset\s*:\s*(\S+)")

HEARTBEAT_RE = re.compile(
    r"heartbeat:\s*#(?P<beat>\d+)\s+up\s+(?P<up>\d+)s\s*\|\s*"
    r"RAM\s+(?P<ram>\d+)\s*KB\s*\(min\s+(?P<min>\d+)\s*KB"
    r"(?:,\s*max\s+(?P<max>\d+)\s*KB)?\)\s*\|\s*"
    r"PSRAM\s+(?P<psram>\d+)\s*KB"
    r"(?:\s*\|\s*MQTT\s+(?P<mqtt_state>\S+)\s+"
    r"c=(?P<c>\d+)\s+d=(?P<d>\d+)\s+q=(?P<q>\d+)"
    r"(?:\s+ef=(?P<ef>\d+)\s+dr=(?P<dr>\d+))?)?"
)

MQTT_CONNECTED_RE = re.compile(r"mqtt:\s*CONNECTED\b")
MQTT_DISCONNECTED_RE = re.compile(r"mqtt:\s*DISCONNECTED\b")
WIFI_DOWN_RE = re.compile(r"mqtt:\s*Wi-Fi down:\s*MQTT paused")
OFFLINE_KEPT_RE = re.compile(r"mqtt:\s*Offline:\s*kept\s+")
OFFLINE_FLUSH_RE = re.compile(r"mqtt:\s*Sending\s+(\d+)\s+event\(s\)\s+from while offline")
OFFLINE_PAUSED_RE = re.compile(r"mqtt:\s*Offline flush paused")
OFFLINE_DROP_RE = re.compile(r"mqtt:\s*Offline queue full:\s*oldest event dropped")
ENQUEUE_FAIL_RE = re.compile(r"mqtt:\s*Status not queued")
TX_JSON_RE = re.compile(r"mqtt:\s*TX\s+(\{.*\})\s*$")
CRASH_MARKER_RE = re.compile(
    r"(Guru Meditation Error|Task watchdog got triggered|assert failed|"
    r"Core dump|Backtrace:|Previous run ended in a FAULT)",
    re.IGNORECASE,
)

FAULT_RESETS = {
    "CRASH",
    "INTERRUPT_WATCHDOG",
    "TASK_WATCHDOG",
    "OTHER_WATCHDOG",
    "BROWNOUT",
}

HELLO_WAIT_MS = 1500
RETRY_MS = 1000
OFFLINE_QUEUE_CAP = 16
U32_MASK = 0xFFFFFFFF


def utc_now_iso() -> str:
    return dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%S.%f")[:-3] + "Z"


def redact_secrets(text: str) -> str:
    """Scrub private keys, URL credentials, bearer tokens, and secret KV pairs."""
    redacted = PEM_PRIVATE_KEY_RE.sub("[REDACTED_PRIVATE_KEY]", text)
    redacted = URL_CREDENTIALS_RE.sub(r"\1[REDACTED]:[REDACTED]@", redacted)
    redacted = AUTH_BEARER_RE.sub(r"\1[REDACTED]", redacted)
    return SECRET_KV_RE.sub(r"\1[REDACTED]", redacted)


def find_unredacted_secrets(text: str) -> List[str]:
    """Return rule names for any secret-like material that is not redacted."""
    findings: List[str] = []
    if PEM_PRIVATE_KEY_RE.search(text):
        findings.append("pem_private_key")
    for m in URL_CREDENTIALS_RE.finditer(text):
        if m.group(3) != "[REDACTED]":
            findings.append("url_credentials")
            break
    for m in AUTH_BEARER_RE.finditer(text):
        if m.group(2) != "[REDACTED]":
            findings.append("bearer_token")
            break
    for m in SECRET_KV_RE.finditer(text):
        val = m.group(2).strip("\"'")
        if val != "[REDACTED]" and not val.lower().startswith("bearer "):
            findings.append("secret_kv")
            break
    return findings


def detect_git_commit_sha() -> str:
    """Return current HEAD commit SHA if available, otherwise 'unspecified'."""
    try:
        result = subprocess.run(
            ["git", "rev-parse", "HEAD"],
            capture_output=True,
            text=True,
            timeout=5,
            check=False,
        )
        sha = result.stdout.strip()
        if result.returncode == 0 and sha:
            return sha
    except (OSError, subprocess.SubprocessError):
        pass
    return "unspecified"


def strip_ansi(line: str) -> str:
    return ANSI_RE.sub("", line).rstrip("\r\n")


def parse_line_timestamp(line: str) -> Tuple[Optional[str], str]:
    clean = strip_ansi(line)
    m = TIMESTAMP_PREFIX_RE.match(clean)
    if m:
        return m.group("ts"), m.group("body")
    return None, clean


def linear_slope_per_hour(samples: Sequence[Tuple[float, float]]) -> Optional[float]:
    """Return OLS slope (y units per hour) given (uptime_s, value) pairs."""
    if len(samples) < 2:
        return None
    xs = [s[0] / 3600.0 for s in samples]
    ys = [s[1] for s in samples]
    x_mean = sum(xs) / len(xs)
    y_mean = sum(ys) / len(ys)
    denom = sum((x - x_mean) ** 2 for x in xs)
    if denom == 0.0:
        return None
    numer = sum((x - x_mean) * (y - y_mean) for x, y in zip(xs, ys))
    return numer / denom


def _status(ok: Optional[bool]) -> str:
    if ok is True:
        return "PASS"
    if ok is False:
        return "FAIL"
    return "INCONCLUSIVE"


def analyze_log_lines(
    lines: Iterable[str],
    *,
    target_hours: float = 24.0,
    max_heap_drop_kb: float = 16.0,
    max_heap_slope_kb_per_hour: float = -0.5,
    max_min_heap_drop_kb: float = 16.0,
    max_block_drop_kb: float = 16.0,
    max_psram_drop_kb: float = 32.0,
    max_psram_slope_kb_per_hour: float = -1.0,
    source: str = "firmware_log",
    metadata: Optional[dict[str, Any]] = None,
) -> dict[str, Any]:
    """Parse firmware monitor output and return structured soak evaluation."""
    boots: List[dict[str, Any]] = []
    cur_boot: Optional[dict[str, Any]] = None
    heartbeats: List[dict[str, Any]] = []
    crash_lines: List[str] = []
    timestamps: List[str] = []
    tx_messages: List[dict[str, Any]] = []
    invalid_tx_json = 0

    mqtt_connects = 0
    mqtt_disconnects = 0
    broker_disconnects = 0
    wifi_pauses = 0
    offline_kept = 0
    offline_flushes = 0
    offline_flush_paused = 0
    offline_dropped = 0
    enqueue_failures = 0
    mqtt_currently_connected: Optional[bool] = None
    awaiting_hello_after_connect = False
    hellos_received = 0
    missing_hellos = 0
    uptime_regressions = 0
    last_up_s: Optional[int] = None
    total_lines = 0

    for raw in lines:
        total_lines += 1
        ts, body = parse_line_timestamp(raw)
        if ts:
            timestamps.append(ts)

        if "PackCheck cart firmware" in body:
            cur_boot = {
                "timestamp": ts,
                "version": None,
                "idf": None,
                "chip": None,
                "flash_mb": None,
                "psram_mb": None,
                "reset_reason": None,
            }
            boots.append(cur_boot)
        elif cur_boot is not None:
            if (m := BOOT_VERSION_RE.search(body)) and cur_boot["version"] is None:
                cur_boot["version"] = m.group(1)
            elif (m := BOOT_IDF_RE.search(body)) and cur_boot["idf"] is None:
                cur_boot["idf"] = m.group(1)
            elif (m := BOOT_CHIP_RE.search(body)) and cur_boot["chip"] is None:
                cur_boot["chip"] = m.group(1)
            elif (m := BOOT_FLASH_RE.search(body)) and cur_boot["flash_mb"] is None:
                cur_boot["flash_mb"] = int(m.group(1))
            elif (m := BOOT_PSRAM_RE.search(body)) and cur_boot["psram_mb"] is None:
                cur_boot["psram_mb"] = int(m.group(1))
            elif (m := BOOT_RESET_RE.search(body)) and cur_boot["reset_reason"] is None:
                cur_boot["reset_reason"] = m.group(1)

        if CRASH_MARKER_RE.search(body):
            crash_lines.append(redact_secrets(body))

        if hm := HEARTBEAT_RE.search(body):
            up_s = int(hm.group("up"))
            if last_up_s is not None and up_s < last_up_s:
                uptime_regressions += 1
            last_up_s = up_s
            hb = {
                "timestamp": ts,
                "beat": int(hm.group("beat")),
                "up_s": up_s,
                "ram_kb": int(hm.group("ram")),
                "min_ram_kb": int(hm.group("min")),
                "max_block_kb": int(hm.group("max")) if hm.group("max") else None,
                "psram_kb": int(hm.group("psram")),
                "mqtt_state": hm.group("mqtt_state"),
                "mqtt_connects": int(hm.group("c")) if hm.group("c") else None,
                "mqtt_disconnects": int(hm.group("d")) if hm.group("d") else None,
                "mqtt_queued": int(hm.group("q")) if hm.group("q") else None,
                "mqtt_enqueue_failures": int(hm.group("ef")) if hm.group("ef") else None,
                "mqtt_dropped_oldest": int(hm.group("dr")) if hm.group("dr") else None,
            }
            heartbeats.append(hb)
            continue

        if MQTT_CONNECTED_RE.search(body):
            if awaiting_hello_after_connect:
                missing_hellos += 1
            mqtt_connects += 1
            mqtt_currently_connected = True
            awaiting_hello_after_connect = True
        elif MQTT_DISCONNECTED_RE.search(body):
            mqtt_disconnects += 1
            broker_disconnects += 1
            mqtt_currently_connected = False
            if awaiting_hello_after_connect:
                missing_hellos += 1
            awaiting_hello_after_connect = False
        elif WIFI_DOWN_RE.search(body):
            wifi_pauses += 1
            if mqtt_currently_connected:
                mqtt_disconnects += 1
            mqtt_currently_connected = False
            if awaiting_hello_after_connect:
                missing_hellos += 1
            awaiting_hello_after_connect = False
        elif OFFLINE_KEPT_RE.search(body):
            offline_kept += 1
        elif OFFLINE_FLUSH_RE.search(body):
            offline_flushes += 1
        elif OFFLINE_PAUSED_RE.search(body):
            offline_flush_paused += 1
        elif OFFLINE_DROP_RE.search(body):
            offline_dropped += 1
        elif ENQUEUE_FAIL_RE.search(body):
            enqueue_failures += 1
        elif tm := TX_JSON_RE.search(body):
            raw_json = tm.group(1)
            try:
                payload = json.loads(raw_json)
            except json.JSONDecodeError:
                invalid_tx_json += 1
                continue
            tx_messages.append({"timestamp": ts, "payload": payload})
            if "fw" in payload and "up" in payload:
                hellos_received += 1
                awaiting_hello_after_connect = False

    if awaiting_hello_after_connect:
        missing_hellos += 1

    # Uptime & duration
    if heartbeats:
        start_up_s = heartbeats[0]["up_s"]
        end_up_s = heartbeats[-1]["up_s"]
        span_s = max(0, end_up_s - start_up_s) if uptime_regressions == 0 else end_up_s
    else:
        start_up_s = 0
        end_up_s = 0
        span_s = 0
    duration_hours = span_s / 3600.0

    # Heap trend (internal RAM, min free RAM, largest contiguous block, PSRAM)
    ram_samples = [(float(h["up_s"]), float(h["ram_kb"])) for h in heartbeats]
    psram_samples = [(float(h["up_s"]), float(h["psram_kb"])) for h in heartbeats]
    ram_start = heartbeats[0]["ram_kb"] if heartbeats else None
    ram_end = heartbeats[-1]["ram_kb"] if heartbeats else None
    ram_min = min((h["min_ram_kb"] for h in heartbeats), default=None)
    ram_net_drop = (ram_start - ram_end) if (ram_start is not None and ram_end is not None) else None
    ram_slope = linear_slope_per_hour(ram_samples) if uptime_regressions == 0 else None

    min_ram_start = heartbeats[0]["min_ram_kb"] if heartbeats else None
    min_ram_end = heartbeats[-1]["min_ram_kb"] if heartbeats else None
    min_ram_net_drop = (
        (min_ram_start - min_ram_end)
        if (min_ram_start is not None and min_ram_end is not None)
        else None
    )

    psram_start = heartbeats[0]["psram_kb"] if heartbeats else None
    psram_end = heartbeats[-1]["psram_kb"] if heartbeats else None
    psram_net_drop = (
        (psram_start - psram_end)
        if (psram_start is not None and psram_end is not None)
        else None
    )
    psram_slope = linear_slope_per_hour(psram_samples) if uptime_regressions == 0 else None

    block_vals = [h["max_block_kb"] for h in heartbeats if h["max_block_kb"] is not None]
    min_max_block = min(block_vals) if block_vals else None
    max_block_start = block_vals[0] if block_vals else None
    max_block_end = block_vals[-1] if block_vals else None
    max_block_net_drop = (
        (max_block_start - max_block_end)
        if (max_block_start is not None and max_block_end is not None)
        else None
    )

    # Counters from last heartbeat (if present) override lower-bound log counts
    last_hb = heartbeats[-1] if heartbeats else {}
    reported_dropped = last_hb.get("mqtt_dropped_oldest") or 0
    effective_dropped = max(offline_dropped, reported_dropped)

    # Reset check
    fault_boots = [b for b in boots if b.get("reset_reason") in FAULT_RESETS]
    reset_ok: Optional[bool]
    if total_lines == 0:
        reset_ok = None
    elif len(boots) > 1 or fault_boots or crash_lines or uptime_regressions > 0:
        reset_ok = False
    else:
        reset_ok = True

    # Heap stability check across free RAM, min free RAM, largest block, and PSRAM
    heap_ok: Optional[bool]
    if len(heartbeats) < 2:
        heap_ok = None
    else:
        drop_fail = ram_net_drop is not None and ram_net_drop > max_heap_drop_kb
        slope_fail = (
            ram_slope is not None
            and duration_hours >= 0.5
            and ram_slope < max_heap_slope_kb_per_hour
        )
        min_heap_fail = (
            min_ram_net_drop is not None and min_ram_net_drop > max_min_heap_drop_kb
        )
        block_fail = (
            max_block_net_drop is not None and max_block_net_drop > max_block_drop_kb
        )
        psram_drop_fail = (
            psram_net_drop is not None and psram_net_drop > max_psram_drop_kb
        )
        psram_slope_fail = (
            psram_slope is not None
            and duration_hours >= 0.5
            and psram_slope < max_psram_slope_kb_per_hour
        )
        heap_ok = not (
            drop_fail
            or slope_fail
            or min_heap_fail
            or block_fail
            or psram_drop_fail
            or psram_slope_fail
        )

    # MQTT recovery check: require both broker outage (Wi-Fi intact) and Wi-Fi outage
    mqtt_ok: Optional[bool]
    if mqtt_connects == 0 and mqtt_disconnects == 0 and wifi_pauses == 0:
        mqtt_ok = None
    elif effective_dropped > 0:
        mqtt_ok = False
    elif (broker_disconnects > 0 or wifi_pauses > 0) and (
        mqtt_currently_connected is not True or mqtt_connects == 0
    ):
        mqtt_ok = False
    elif broker_disconnects == 0 or wifi_pauses == 0:
        # Must exercise both a broker outage (Wi-Fi intact) and a Wi-Fi/AP outage.
        mqtt_ok = None
    else:
        mqtt_ok = True

    # Status continuity check
    negative_ago = any(
        isinstance(m["payload"].get("ago"), (int, float)) and m["payload"]["ago"] < 0
        for m in tx_messages
    )
    continuity_ok: Optional[bool]
    if not tx_messages and mqtt_connects == 0:
        continuity_ok = None
    elif invalid_tx_json > 0 or missing_hellos > 0 or negative_ago or uptime_regressions > 0:
        continuity_ok = False
    else:
        continuity_ok = True

    # Duration check
    if duration_hours >= target_hours:
        duration_ok: Optional[bool] = True
    else:
        duration_ok = None

    checks = {
        "no_unexpected_resets": {
            "status": _status(reset_ok),
            "detail": (
                f"boots={len(boots)}, fault_resets={len(fault_boots)}, "
                f"uptime_regressions={uptime_regressions}, crash_markers={len(crash_lines)}"
            ),
        },
        "heap_stability": {
            "status": _status(heap_ok),
            "detail": (
                f"samples={len(heartbeats)}, ram_start={ram_start}KB, ram_end={ram_end}KB, "
                f"ram_min={ram_min}KB, ram_drop={ram_net_drop}KB, "
                f"ram_slope={round(ram_slope, 3) if ram_slope is not None else 'n/a'}KB/h, "
                f"min_ram_drop={min_ram_net_drop}KB, "
                f"max_block_drop={max_block_net_drop}KB, "
                f"min_largest_block={min_max_block}KB, "
                f"psram_drop={psram_net_drop}KB, "
                f"psram_slope={round(psram_slope, 3) if psram_slope is not None else 'n/a'}KB/h"
            ),
        },
        "mqtt_recovery": {
            "status": _status(mqtt_ok),
            "detail": (
                f"connects={mqtt_connects}, broker_disconnects={broker_disconnects}, "
                f"wifi_pauses={wifi_pauses}, end_connected={mqtt_currently_connected}, "
                f"enqueue_failures={enqueue_failures}, dropped_oldest={effective_dropped}"
            ),
        },
        "status_continuity": {
            "status": _status(continuity_ok),
            "detail": (
                f"tx_messages={len(tx_messages)}, hellos={hellos_received}, "
                f"missing_hellos={missing_hellos}, invalid_json={invalid_tx_json}, "
                f"offline_kept={offline_kept}, offline_flushes={offline_flushes}, "
                f"flush_paused={offline_flush_paused}"
            ),
        },
        "duration_target": {
            "status": _status(duration_ok),
            "detail": f"observed={duration_hours:.3f}h, target={target_hours:.1f}h",
        },
    }

    statuses = {c["status"] for c in checks.values()}
    if "FAIL" in statuses:
        overall = "FAIL"
    elif "INCONCLUSIVE" in statuses:
        overall = "INCONCLUSIVE"
    else:
        overall = "PASS"

    first_boot = boots[0] if boots else {}
    return {
        "source": source,
        "overall": overall,
        "target_hours": target_hours,
        "metadata": metadata or {},
        "device": {
            "firmware_version": first_boot.get("version"),
            "esp_idf": first_boot.get("idf"),
            "chip": first_boot.get("chip"),
            "flash_mb": first_boot.get("flash_mb"),
            "psram_mb": first_boot.get("psram_mb"),
            "initial_reset_reason": first_boot.get("reset_reason"),
            "boot_count": len(boots),
            "fault_reset_count": len(fault_boots),
        },
        "timestamps": {
            "first": timestamps[0] if timestamps else None,
            "last": timestamps[-1] if timestamps else None,
        },
        "uptime": {
            "start_s": start_up_s,
            "end_s": end_up_s,
            "span_s": span_s,
            "duration_hours": round(duration_hours, 4),
            "regressions": uptime_regressions,
        },
        "memory": {
            "heartbeat_samples": len(heartbeats),
            "ram_start_kb": ram_start,
            "ram_end_kb": ram_end,
            "ram_min_kb": ram_min,
            "ram_net_drop_kb": ram_net_drop,
            "ram_slope_kb_per_hour": round(ram_slope, 4) if ram_slope is not None else None,
            "min_ram_start_kb": min_ram_start,
            "min_ram_end_kb": min_ram_end,
            "min_ram_net_drop_kb": min_ram_net_drop,
            "max_block_start_kb": max_block_start,
            "max_block_end_kb": max_block_end,
            "max_block_net_drop_kb": max_block_net_drop,
            "min_largest_block_kb": min_max_block,
            "psram_start_kb": psram_start,
            "psram_end_kb": psram_end,
            "psram_net_drop_kb": psram_net_drop,
            "psram_slope_kb_per_hour": round(psram_slope, 4) if psram_slope is not None else None,
        },
        "mqtt": {
            "connects": mqtt_connects,
            "disconnects": mqtt_disconnects,
            "broker_disconnects": broker_disconnects,
            "wifi_pauses": wifi_pauses,
            "end_connected": mqtt_currently_connected,
            "offline_kept": offline_kept,
            "offline_flushes": offline_flushes,
            "offline_flush_paused": offline_flush_paused,
            "dropped_oldest": effective_dropped,
            "enqueue_failures": enqueue_failures,
            "tx_messages": len(tx_messages),
            "hellos_received": hellos_received,
            "missing_hellos": missing_hellos,
            "invalid_tx_json": invalid_tx_json,
        },
        "crash_markers": crash_lines[:20],
        "checks": checks,
    }


def format_markdown_report(report: dict[str, Any]) -> str:
    dev = report["device"]
    lines = [
        f"## Soak Test Report ({report['source']})",
        "",
        f"**Overall verdict:** `{report['overall']}`",
        "",
        "| Field | Value |",
        "|---|---|",
        f"| Firmware version | `{dev.get('firmware_version') or 'unknown'}` |",
        f"| ESP-IDF | `{dev.get('esp_idf') or 'unknown'}` |",
        f"| Hardware | `{dev.get('chip') or 'unknown'}` (flash: {dev.get('flash_mb')} MB, PSRAM: {dev.get('psram_mb')} MB) |",
        f"| Observed uptime span | `{report['uptime']['duration_hours']} h` ({report['uptime']['span_s']} s) |",
        f"| Target duration | `{report['target_hours']} h` |",
        f"| Boot / reset count | `{dev['boot_count']}` (fault resets: `{dev['fault_reset_count']}`) |",
        f"| First timestamp | `{report['timestamps']['first'] or 'none'}` |",
        f"| Last timestamp | `{report['timestamps']['last'] or 'none'}` |",
        "",
        "### Verification Checks",
        "",
        "| Check | Status | Detail |",
        "|---|---|---|",
    ]
    for name, check in report["checks"].items():
        lines.append(f"| `{name}` | **{check['status']}** | {check['detail']} |")
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------------------
# Host-side simulation of logic/mqtt_recovery.h + mqtt_link recovery flow
# ---------------------------------------------------------------------------


@dataclasses.dataclass
class SimStatus:
    task_status: str
    task_id: str = ""
    occupied: bool = False
    moving: bool = False
    floor: int = 1
    battery: int = 85
    fault: str = "NONE"
    refused: str = ""


class _RecoverySim:
    """Mirrors firmware/main/logic/mqtt_recovery.h and mqtt_link.cpp behavior."""

    def __init__(self, *, fixed_behavior: bool = True, queue_cap: int = OFFLINE_QUEUE_CAP):
        self.fixed_behavior = fixed_behavior
        self.queue_cap = queue_cap
        self.queue: Deque[Tuple[SimStatus, int]] = collections.deque()
        self.connected = False
        self.hello_pending = False
        self.retry_wait = False
        self.connected_at_ms = 0
        self.retry_since_ms = 0
        self.have_latest = False
        self.latest = SimStatus("IDLE")
        self.last_task_status = ""
        self.last_task_id = ""
        self.connects = 0
        self.disconnects = 0
        self.enqueue_failures = 0
        self.dropped_oldest = 0
        self.next_enqueue_fail = False
        self.delivered: List[dict[str, Any]] = []
        self.log_lines: List[str] = []

    @staticmethod
    def _elapsed(now_ms: int, since_ms: int, duration_ms: int) -> bool:
        return ((now_ms - since_ms) & U32_MASK) >= duration_ms

    @staticmethod
    def _ago(now_ms: int, event_ms: int) -> int:
        return ((now_ms - event_ms) & U32_MASK) // 1000

    def _log(self, ts: str, msg: str) -> None:
        self.log_lines.append(f"[{ts}] {msg}")

    def _is_task_event(self, s: SimStatus) -> bool:
        if s.refused:
            return True
        if not self.have_latest:
            return False
        return s.task_status != self.last_task_status or s.task_id != self.last_task_id

    def _publish(self, ts: str, s: SimStatus, now_ms: int, *, hello: bool = False, ago: int = -1) -> bool:
        if self.next_enqueue_fail:
            self.next_enqueue_fail = False
            self.enqueue_failures += 1
            self._log(ts, "W (0) mqtt: Status not queued (rc=-2)")
            return False
        payload: dict[str, Any] = {
            "taskStatus": s.task_status,
            "occupancy": "OCCUPIED" if s.occupied else "EMPTY",
            "motion": "MOVING" if s.moving else "STATIONARY",
            "floor": s.floor,
            "battery": s.battery,
            "fault": s.fault,
        }
        if s.task_id:
            payload["taskId"] = s.task_id
        if s.refused:
            payload["refused"] = s.refused
        if hello:
            payload["fw"] = "0.15.3-sim"
            payload["rssi"] = -61
            payload["up"] = (now_ms & U32_MASK) // 1000
        if ago >= 0:
            payload["ago"] = ago
        self.delivered.append(payload)
        self._log(ts, f"I (0) mqtt: TX {json.dumps(payload, separators=(',', ':'))}")
        return True

    def _queue_push(self, ts: str, s: SimStatus, now_ms: int) -> None:
        if len(self.queue) == self.queue_cap:
            self.queue.popleft()
            self.dropped_oldest += 1
            self._log(ts, "W (0) mqtt: Offline queue full: oldest event dropped")
        self.queue.append((dataclasses.replace(s), now_ms & U32_MASK))
        self._log(ts, f"I (0) mqtt: Offline: kept {s.task_status} ({len(self.queue)} queued)")

    def on_connect(self, ts: str, now_ms: int) -> None:
        self.connected = True
        self.connects += 1
        self.hello_pending = True
        self.retry_wait = False
        self.connected_at_ms = now_ms & U32_MASK
        self._log(
            ts,
            f"I (0) mqtt: CONNECTED to sim-broker:8883 as \"h1-SIM\" "
            f"(connects={self.connects} disconnects={self.disconnects} queued={len(self.queue)})",
        )

    def on_disconnect(self, ts: str, *, wifi_down: bool = False) -> None:
        if self.connected:
            self.disconnects += 1
        self.connected = False
        self.hello_pending = False
        self.retry_wait = False
        if wifi_down:
            self._log(ts, "W (0) mqtt: Wi-Fi down: MQTT paused until Wi-Fi is back")
        else:
            self._log(ts, "W (0) mqtt: DISCONNECTED: reconnecting in 5 s")

    def on_status(self, ts: str, s: SimStatus, now_ms: int) -> None:
        event = self._is_task_event(s)
        if self.fixed_behavior:
            live = self.connected and not self.hello_pending and len(self.queue) == 0
        else:
            live = self.connected and not self.hello_pending

        if live:
            ok = self._publish(ts, s, now_ms)
            if not ok and self.fixed_behavior and event:
                self._queue_push(ts, s, now_ms)
                self.retry_wait = True
                self.retry_since_ms = now_ms & U32_MASK
        elif event:
            self._queue_push(ts, s, now_ms)

        prev_task_id = self.latest.task_id if self.have_latest else ""
        if not s.refused:
            self.last_task_status = s.task_status
            self.last_task_id = s.task_id
        self.latest = dataclasses.replace(s)
        if self.latest.refused:
            self.latest.task_id = prev_task_id if self.have_latest else ""
            self.latest.refused = ""
        self.have_latest = True

    def tick(self, ts: str, now_ms: int) -> None:
        now_ms &= U32_MASK
        if not self.connected:
            return
        if self.fixed_behavior:
            if self.queue:
                due = (
                    self._elapsed(now_ms, self.retry_since_ms, RETRY_MS)
                    if self.retry_wait
                    else (
                        self._elapsed(now_ms, self.connected_at_ms, HELLO_WAIT_MS)
                        if self.hello_pending
                        else True
                    )
                )
                if due:
                    self._log(ts, f"I (0) mqtt: Sending {len(self.queue)} event(s) from while offline")
                    while self.queue:
                        item, at_ms = self.queue[0]
                        if not self._publish(ts, item, now_ms, ago=self._ago(now_ms, at_ms)):
                            self.retry_wait = True
                            self.retry_since_ms = now_ms
                            self._log(
                                ts,
                                f"W (0) mqtt: Offline flush paused: {len(self.queue)} event(s) remain queued",
                            )
                            return
                        self.queue.popleft()
                    self.retry_wait = False

            if self.hello_pending and not self.queue:
                hello_due = (
                    self._elapsed(now_ms, self.retry_since_ms, RETRY_MS)
                    if self.retry_wait
                    else self._elapsed(now_ms, self.connected_at_ms, HELLO_WAIT_MS)
                )
                if hello_due:
                    if not self.have_latest or self._publish(ts, self.latest, now_ms, hello=True):
                        self.hello_pending = False
                        self.retry_wait = False
                    else:
                        self.retry_wait = True
                        self.retry_since_ms = now_ms
        else:
            if self.hello_pending and self._elapsed(now_ms, self.connected_at_ms, HELLO_WAIT_MS):
                self.hello_pending = False
                if self.queue:
                    self._log(ts, f"I (0) mqtt: Sending {len(self.queue)} event(s) from while offline")
                while self.queue:
                    item, at_ms = self.queue.popleft()
                    self._publish(ts, item, now_ms, ago=self._ago(now_ms, at_ms))
                if self.have_latest:
                    self._publish(ts, self.latest, now_ms, hello=True)


def run_simulation(
    *,
    hours: float = 72.0,
    fixed_behavior: bool = True,
    wall_clock_seconds: float = 0.0,
) -> dict[str, Any]:
    """Run an accelerated host simulation of mqtt_link recovery across `hours`."""
    sim = _RecoverySim(fixed_behavior=fixed_behavior)
    base_time = dt.datetime(2026, 12, 27, 0, 0, 0, tzinfo=dt.timezone.utc)
    sim.log_lines.extend([
        f"[{base_time.strftime('%Y-%m-%dT%H:%M:%S.000Z')}] I (0) sysinfo: PackCheck cart firmware",
        f"[{base_time.strftime('%Y-%m-%dT%H:%M:%S.000Z')}] I (0) sysinfo: Version     : 0.15.3-sim",
        f"[{base_time.strftime('%Y-%m-%dT%H:%M:%S.000Z')}] I (0) sysinfo: ESP-IDF     : host-simulation",
        f"[{base_time.strftime('%Y-%m-%dT%H:%M:%S.000Z')}] I (0) sysinfo: Chip        : HOST_SIMULATION (not ESP32-S3 hardware)",
        f"[{base_time.strftime('%Y-%m-%dT%H:%M:%S.000Z')}] I (0) sysinfo: Flash       : 16 MB",
        f"[{base_time.strftime('%Y-%m-%dT%H:%M:%S.000Z')}] I (0) sysinfo: PSRAM       : 8 MB",
        f"[{base_time.strftime('%Y-%m-%dT%H:%M:%S.000Z')}] I (0) sysinfo: Last reset  : POWER_ON",
    ])

    def fmt_ts(sec: int) -> str:
        return (base_time + dt.timedelta(seconds=sec)).strftime("%Y-%m-%dT%H:%M:%S.000Z")

    total_seconds = max(60, int(hours * 3600))
    now_s = 0
    now_ms = 0
    sim.on_connect(fmt_ts(now_s), now_ms)
    sim.on_status(fmt_ts(now_s), SimStatus("IDLE"), now_ms)
    now_s += 2
    now_ms += 2000
    sim.tick(fmt_ts(now_s), now_ms)

    expected_events: List[Tuple[str, str]] = []
    expected_task_ids: List[str] = []
    beat = 0
    next_hb = 60
    next_task = 900
    next_outage = 1800
    task_seq = 0
    outage_seq = 0
    start_wall = time.monotonic()

    while now_s < total_seconds:
        # Optional brief wall-clock stress pacing for live soak verification
        if wall_clock_seconds > 0 and (time.monotonic() - start_wall) >= wall_clock_seconds:
            break

        if now_s >= next_outage:
            outage_seq += 1
            mode = outage_seq % 3
            if mode == 1:
                # Controlled broker disconnect with offline task + refusal
                sim.on_disconnect(fmt_ts(now_s), wifi_down=False)
                tid = f"SIM-{task_seq + 1}"
                task_seq += 1
                expected_task_ids.append(tid)
                for st_name in ("WAITING_FOR_ACCEPT", "WAITING", "IN_PROGRESS", "CART_REACHED_GUEST", "COMPLETED"):
                    now_s += 2
                    now_ms += 2000
                    expected_events.append((tid, st_name))
                    sim.on_status(fmt_ts(now_s), SimStatus(st_name, tid), now_ms)
                    if st_name == "WAITING":
                        sim.on_status(fmt_ts(now_s), SimStatus("WAITING", f"REF-{task_seq}", refused="BUSY"), now_ms)
                now_s += 2
                now_ms += 2000
                sim.on_status(fmt_ts(now_s), SimStatus("IDLE"), now_ms)
                now_s += 5
                now_ms += 5000
                sim.on_connect(fmt_ts(now_s), now_ms)
                now_s += 2
                now_ms += 2000
                # Inject transient outbox full failure on first flush attempt
                sim.next_enqueue_fail = True
                sim.tick(fmt_ts(now_s), now_ms)
                now_s += 2
                now_ms += 2000
                sim.tick(fmt_ts(now_s), now_ms)
            elif mode == 2:
                # Controlled Wi-Fi outage + reconnect flap after hello recovery
                sim.on_disconnect(fmt_ts(now_s), wifi_down=True)
                tid = f"SIM-{task_seq + 1}"
                task_seq += 1
                expected_task_ids.append(tid)
                now_s += 3
                now_ms += 3000
                expected_events.append((tid, "WAITING_FOR_ACCEPT"))
                sim.on_status(fmt_ts(now_s), SimStatus("WAITING_FOR_ACCEPT", tid), now_ms)
                now_s += 5
                now_ms += 5000
                sim.on_connect(fmt_ts(now_s), now_ms)
                now_s += 2
                now_ms += 2000
                sim.tick(fmt_ts(now_s), now_ms)
                # A second disconnect after the post-connect hello was sent
                now_s += 1
                now_ms += 1000
                sim.on_disconnect(fmt_ts(now_s), wifi_down=False)
                now_s += 5
                now_ms += 5000
                sim.on_connect(fmt_ts(now_s), now_ms)
                now_s += 2
                now_ms += 2000
                sim.tick(fmt_ts(now_s), now_ms)
                now_s += 2
                now_ms += 2000
                expected_events.append((tid, "COMPLETED"))
                sim.on_status(fmt_ts(now_s), SimStatus("COMPLETED", tid), now_ms)
                sim.on_status(fmt_ts(now_s), SimStatus("IDLE"), now_ms)
            else:
                # Silent broker drop: enqueue fails while connected==True
                tid = f"SIM-{task_seq + 1}"
                task_seq += 1
                expected_task_ids.append(tid)
                sim.next_enqueue_fail = True
                expected_events.append((tid, "WAITING_FOR_ACCEPT"))
                sim.on_status(fmt_ts(now_s), SimStatus("WAITING_FOR_ACCEPT", tid), now_ms)
                now_s += 2
                now_ms += 2000
                sim.tick(fmt_ts(now_s), now_ms)
                now_s += 2
                now_ms += 2000
                expected_events.append((tid, "COMPLETED"))
                sim.on_status(fmt_ts(now_s), SimStatus("COMPLETED", tid), now_ms)
                sim.on_status(fmt_ts(now_s), SimStatus("IDLE"), now_ms)
            next_outage = now_s + 1800

        if now_s >= next_task:
            tid = f"LIVE-{task_seq + 1}"
            task_seq += 1
            expected_task_ids.append(tid)
            for st_name in ("WAITING_FOR_ACCEPT", "WAITING", "IN_PROGRESS", "CART_REACHED_GUEST", "COMPLETED", "IDLE"):
                if st_name != "IDLE":
                    expected_events.append((tid, st_name))
                sim.on_status(fmt_ts(now_s), SimStatus(st_name, "" if st_name == "IDLE" else tid), now_ms)
                now_s += 1
                now_ms += 1000
            next_task = now_s + 900

        if now_s >= next_hb:
            beat += 1
            sim._log(
                fmt_ts(now_s),
                f"I ({now_ms}) heartbeat: #{beat} up {now_s}s | "
                f"RAM 196 KB (min 184 KB, max 112 KB) | PSRAM 7890 KB | "
                f"MQTT {'CONNECTED' if sim.connected else 'CONNECTING'} "
                f"c={sim.connects} d={sim.disconnects} q={len(sim.queue)} "
                f"ef={sim.enqueue_failures} dr={sim.dropped_oldest}",
            )
            next_hb = now_s + 60

        now_s += 60
        now_ms += 60_000

    # Ensure final heartbeat at end of run
    beat += 1
    sim._log(
        fmt_ts(now_s),
        f"I ({now_ms}) heartbeat: #{beat} up {now_s}s | "
        f"RAM 196 KB (min 184 KB, max 112 KB) | PSRAM 7890 KB | "
        f"MQTT {'CONNECTED' if sim.connected else 'CONNECTING'} "
        f"c={sim.connects} d={sim.disconnects} q={len(sim.queue)} "
        f"ef={sim.enqueue_failures} dr={sim.dropped_oldest}",
    )

    delivered_ids = {m.get("taskId") for m in sim.delivered if m.get("taskId")}
    delivered_events = {
        (m.get("taskId"), m.get("taskStatus"))
        for m in sim.delivered
        if m.get("taskId") and not m.get("refused")
    }
    missing_task_ids = [tid for tid in expected_task_ids if tid not in delivered_ids]
    missing_events = [ev for ev in expected_events if ev not in delivered_events]
    report = analyze_log_lines(
        sim.log_lines,
        target_hours=min(hours, 24.0),
        source="host_simulation (NOT ESP32-S3 hardware)",
        metadata={
            "mode": "fixed_behavior" if fixed_behavior else "legacy_buggy_behavior",
            "simulated_hours": hours,
            "physical_hardware": False,
        },
    )
    report["simulation"] = {
        "fixed_behavior": fixed_behavior,
        "simulated_hours": round(now_s / 3600.0, 2),
        "outage_cycles": outage_seq,
        "expected_tasks": len(expected_task_ids),
        "expected_events": len(expected_events),
        "missing_task_ids": missing_task_ids,
        "missing_events": missing_events,
        "remaining_queue": len(sim.queue),
        "elapsed_wall_seconds": round(time.monotonic() - start_wall, 3),
    }
    return report


# ---------------------------------------------------------------------------
# Capture subcommand
# ---------------------------------------------------------------------------


def verify_artifact_dir(
    artifact_dir: pathlib.Path,
    *,
    min_hours: float = 24.0,
) -> Tuple[bool, List[str]]:
    """Validate a committed hardware soak artifact bundle for release gating."""
    errors: List[str] = []
    if not artifact_dir.is_dir():
        return False, [f"Artifact directory does not exist: {artifact_dir}"]

    for name in REQUIRED_ARTIFACT_FILES:
        path = artifact_dir / name
        if not path.is_file():
            errors.append(f"Missing required artifact file: {name}")
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        for finding in find_unredacted_secrets(text):
            errors.append(f"Unredacted secret ({finding}) detected in {name}")

    meta_path = artifact_dir / "metadata.json"
    if meta_path.is_file():
        try:
            meta = json.loads(meta_path.read_text(encoding="utf-8"))
        except json.JSONDecodeError as exc:
            errors.append(f"Invalid metadata.json: {exc}")
            meta = {}
        for field in REQUIRED_METADATA_FIELDS:
            val = meta.get(field)
            if not isinstance(val, str) or not val.strip() or val.strip().lower() == "unspecified":
                errors.append(f"metadata.json missing required field: {field}")
        if meta.get("physical_hardware") is not True:
            errors.append("metadata.json physical_hardware must be true for release evidence")
        if meta.get("credentials_recorded") is not False:
            errors.append("metadata.json credentials_recorded must be false")

    summary_path = artifact_dir / "summary.json"
    if summary_path.is_file():
        try:
            summary = json.loads(summary_path.read_text(encoding="utf-8"))
        except json.JSONDecodeError as exc:
            errors.append(f"Invalid summary.json: {exc}")
            summary = {}
        if summary.get("overall") != "PASS":
            errors.append(f"summary.json overall verdict is {summary.get('overall')!r}, expected 'PASS'")
        duration_h = (summary.get("uptime") or {}).get("duration_hours", 0.0)
        if not isinstance(duration_h, (int, float)) or duration_h < min_hours:
            errors.append(
                f"summary.json uptime.duration_hours={duration_h} is below required {min_hours}h"
            )
        mqtt = summary.get("mqtt") or {}
        if (mqtt.get("broker_disconnects") or 0) < 1:
            errors.append("summary.json must show at least 1 controlled broker disconnect (Wi-Fi intact)")
        if (mqtt.get("wifi_pauses") or 0) < 1:
            errors.append("summary.json must show at least 1 controlled Wi-Fi/AP outage")

    return len(errors) == 0, errors


def cmd_capture(args: argparse.Namespace) -> int:
    out_dir = pathlib.Path(args.output_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    log_path = out_dir / "soak.log"
    meta_path = out_dir / "metadata.json"
    summary_json_path = out_dir / "summary.json"
    summary_md_path = out_dir / "summary.md"

    physical_hw = bool(args.port or args.physical_hardware)
    git_sha = args.git_commit or detect_git_commit_sha()
    controlled_events = []
    for raw_ev in args.event or []:
        if "=" in raw_ev:
            label, ts_val = raw_ev.split("=", 1)
            controlled_events.append({
                "label": redact_secrets(label.strip()),
                "timestamp_utc": ts_val.strip(),
            })
        else:
            controlled_events.append({
                "label": redact_secrets(raw_ev.strip()),
                "timestamp_utc": utc_now_iso(),
            })

    metadata = {
        "started_at_utc": utc_now_iso(),
        "firmware_version": args.firmware_version,
        "git_commit_sha": git_sha,
        "hardware": args.hardware,
        "board_revision": args.board_revision,
        "cart_id": args.cart_id,
        "hotel_id": args.hotel_id,
        "broker_host": args.broker_host,
        "power_mode": args.power_mode,
        "attached_hardware": args.attached_hardware,
        "environment": args.environment,
        "physical_hardware": physical_hw,
        "target_duration_hours": args.target_hours,
        "controlled_events": controlled_events,
        "notes": redact_secrets(args.notes or ""),
        "credentials_recorded": False,
    }

    def iter_source() -> Iterable[str]:
        if args.port:
            try:
                import serial  # type: ignore
            except ImportError as exc:
                raise RuntimeError(
                    "pyserial is required for --port capture (pip install pyserial), "
                    "or pipe `idf.py monitor` into --input -"
                ) from exc
            with serial.Serial(args.port, args.baud, timeout=1) as ser:
                deadline = (
                    time.monotonic() + args.duration_seconds
                    if args.duration_seconds
                    else None
                )
                while deadline is None or time.monotonic() < deadline:
                    raw = ser.readline()
                    if raw:
                        yield raw.decode("utf-8", errors="replace")
        elif args.input == "-" or args.input is None:
            for line in sys.stdin:
                yield line
        else:
            with open(args.input, "r", encoding="utf-8", errors="replace") as fh:
                for line in fh:
                    yield line

    captured: List[str] = []
    with open(log_path, "w", encoding="utf-8") as log_fh:
        try:
            for line in iter_source():
                ts, body = parse_line_timestamp(line)
                ts_out = ts or utc_now_iso()
                redacted = f"[{ts_out}] {redact_secrets(body)}\n"
                log_fh.write(redacted)
                log_fh.flush()
                captured.append(redacted)
        except KeyboardInterrupt:
            pass

    metadata["ended_at_utc"] = utc_now_iso()
    meta_path.write_text(json.dumps(metadata, indent=2) + "\n", encoding="utf-8")

    report = analyze_log_lines(
        captured,
        target_hours=args.target_hours,
        source="hardware_capture" if physical_hw else "log_capture",
        metadata=metadata,
    )
    summary_json_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    md = format_markdown_report(report)
    summary_md_path.write_text(md, encoding="utf-8")
    print(md)
    return 1 if report["overall"] == "FAIL" else 0


def cmd_analyze(args: argparse.Namespace) -> int:
    with open(args.input, "r", encoding="utf-8", errors="replace") as fh:
        report = analyze_log_lines(
            fh,
            target_hours=args.target_hours,
            max_heap_drop_kb=args.max_heap_drop_kb,
            max_heap_slope_kb_per_hour=args.max_heap_slope_kb_per_hour,
            max_min_heap_drop_kb=args.max_min_heap_drop_kb,
            max_block_drop_kb=args.max_block_drop_kb,
            max_psram_drop_kb=args.max_psram_drop_kb,
            max_psram_slope_kb_per_hour=args.max_psram_slope_kb_per_hour,
            source=args.source,
        )
    if args.json_out:
        pathlib.Path(args.json_out).write_text(
            json.dumps(report, indent=2) + "\n", encoding="utf-8"
        )
    md = format_markdown_report(report)
    if args.md_out:
        pathlib.Path(args.md_out).write_text(md, encoding="utf-8")
    print(md)
    if args.strict and report["overall"] != "PASS":
        return 1
    return 1 if report["overall"] == "FAIL" else 0


def cmd_verify_artifacts(args: argparse.Namespace) -> int:
    ok, errors = verify_artifact_dir(
        pathlib.Path(args.artifact_dir),
        min_hours=args.min_hours,
    )
    if ok:
        print(f"PASS: {args.artifact_dir} meets issue #48 release-gate criteria.")
        return 0
    print(f"FAIL: {args.artifact_dir} failed issue #48 release-gate checks:", file=sys.stderr)
    for err in errors:
        print(f"  - {err}", file=sys.stderr)
    return 1


def cmd_simulate(args: argparse.Namespace) -> int:
    report = run_simulation(hours=args.hours, fixed_behavior=not args.legacy_buggy)
    if args.json_out:
        pathlib.Path(args.json_out).write_text(
            json.dumps(report, indent=2) + "\n", encoding="utf-8"
        )
    md = format_markdown_report(report)
    sim_info = report["simulation"]
    md += (
        "\n### Simulation Summary\n\n"
        f"- Mode: `{'fixed' if sim_info['fixed_behavior'] else 'legacy_buggy'}`\n"
        f"- Simulated duration: `{sim_info['simulated_hours']} h`\n"
        f"- Controlled outage cycles: `{sim_info['outage_cycles']}`\n"
        f"- Expected tasks: `{sim_info['expected_tasks']}`\n"
        f"- Expected task transitions: `{sim_info['expected_events']}`\n"
        f"- Missing task IDs: `{len(sim_info['missing_task_ids'])}`\n"
        f"- Missing task transitions: `{len(sim_info['missing_events'])}`\n"
        f"- Remaining queued events: `{sim_info['remaining_queue']}`\n"
        f"- Wall-clock execution time: `{sim_info['elapsed_wall_seconds']} s`\n"
        "\n> Note: This is an accelerated host simulation of the MQTT recovery "
        "state machine. It does **not** substitute for a physical 24-72 h "
        "ESP32-S3 hardware soak test.\n"
    )
    if args.md_out:
        pathlib.Path(args.md_out).write_text(md, encoding="utf-8")
    print(md)
    if sim_info["missing_task_ids"] or sim_info["missing_events"] or report["overall"] == "FAIL":
        return 1
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    cap = sub.add_parser("capture", help="Capture and timestamp serial/stdin logs")
    cap.add_argument("--input", default=None, help="Input log file or '-' for stdin")
    cap.add_argument("--port", default=None, help="Serial port (requires pyserial)")
    cap.add_argument("--baud", type=int, default=115200, help="Serial baud rate")
    cap.add_argument("--duration-seconds", type=int, default=0, help="Optional stop timer")
    cap.add_argument("--output-dir", required=True, help="Directory for soak artifacts")
    cap.add_argument("--firmware-version", default="0.15.3")
    cap.add_argument("--git-commit", default="", help="Git commit SHA (auto-detected if omitted)")
    cap.add_argument("--hardware", default="ESP32-S3 N16R8")
    cap.add_argument("--board-revision", default="unspecified")
    cap.add_argument("--cart-id", default="unspecified")
    cap.add_argument("--hotel-id", default="unspecified")
    cap.add_argument("--broker-host", default="unspecified")
    cap.add_argument("--power-mode", default="auto")
    cap.add_argument("--attached-hardware", default="unspecified")
    cap.add_argument("--environment", default="unspecified")
    cap.add_argument(
        "--physical-hardware",
        action="store_true",
        help="Mark piped/file capture as coming from real ESP32-S3 hardware",
    )
    cap.add_argument(
        "--event",
        action="append",
        default=[],
        help="Controlled event annotation (LABEL=UTC_ISO); repeatable",
    )
    cap.add_argument("--target-hours", type=float, default=24.0)
    cap.add_argument("--notes", default="")
    cap.set_defaults(func=cmd_capture)

    ana = sub.add_parser("analyze", help="Analyze a captured firmware soak log")
    ana.add_argument("--input", required=True, help="Path to captured log file")
    ana.add_argument("--source", default="hardware_log")
    ana.add_argument("--target-hours", type=float, default=24.0)
    ana.add_argument("--max-heap-drop-kb", type=float, default=16.0)
    ana.add_argument("--max-heap-slope-kb-per-hour", type=float, default=-0.5)
    ana.add_argument("--max-min-heap-drop-kb", type=float, default=16.0)
    ana.add_argument("--max-block-drop-kb", type=float, default=16.0)
    ana.add_argument("--max-psram-drop-kb", type=float, default=32.0)
    ana.add_argument("--max-psram-slope-kb-per-hour", type=float, default=-1.0)
    ana.add_argument("--json-out", default=None)
    ana.add_argument("--md-out", default=None)
    ana.add_argument("--strict", action="store_true", help="Exit 1 on INCONCLUSIVE too")
    ana.set_defaults(func=cmd_analyze)

    ver = sub.add_parser(
        "verify-artifacts",
        help="Validate a hardware soak artifact bundle against release-gate rules",
    )
    ver.add_argument("artifact_dir", help="Path to soak artifact directory")
    ver.add_argument("--min-hours", type=float, default=24.0)
    ver.set_defaults(func=cmd_verify_artifacts)

    sim = sub.add_parser("simulate", help="Run host-side MQTT recovery soak simulation")
    sim.add_argument("--hours", type=float, default=72.0)
    sim.add_argument("--legacy-buggy", action="store_true", help="Simulate pre-fix drop behavior")
    sim.add_argument("--json-out", default=None)
    sim.add_argument("--md-out", default=None)
    sim.set_defaults(func=cmd_simulate)

    return parser


def main(argv: Optional[Sequence[str]] = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    return int(args.func(args))


if __name__ == "__main__":
    raise SystemExit(main())
