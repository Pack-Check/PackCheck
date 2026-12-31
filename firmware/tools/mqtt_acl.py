#!/usr/bin/env python3
"""PackCheck MQTT identity & broker ACL generator, verifier, and checklist tool.

Standard-library only (Python 3.10+). Subcommands:
  generate   Emit EMQX 5.x acl.conf, EMQX JSON rules, and Mosquitto acl_file
             for a non-secret cart inventory JSON.
  verify     Execute positive and negative ACL checks across hotels, carts,
             backend, OTA publisher, shared/revoked users, and retained tasks.
  checklist  Emit an executable broker-side acceptance shell script using
             environment variables (never embeds credentials or secrets).
"""

from __future__ import annotations

import argparse
import dataclasses
import json
import pathlib
import re
from typing import Any, Iterable, List, Optional, Sequence, Tuple

HOTEL_ID_RE = re.compile(r"^[1-9][0-9]{0,18}$")
CART_ID_RE = re.compile(r"^[A-Za-z0-9_-]{1,31}$")

BACKEND_USER = "packcheck-backend"
OTA_USER = "packcheck-ota"

CART_PUB_CHANNELS = ("status", "online", "ota/state")
CART_SUB_CHANNELS = ("task", "mode", "ota")

BACKEND_SUB_CHANNELS = ("status", "online", "ota/state")
BACKEND_PUB_CHANNELS = ("task", "mode", "floor")

OTA_PUB_CHANNELS = ("ota",)
OTA_SUB_CHANNELS = ("ota/state", "online")

SHARED_DEV_USERNAMES = frozenset({
    "shared",
    "shared-dev",
    "dev",
    "local",
    "test",
    "demo",
    "default",
    "guest",
    "admin",
    "packcheck",
    "packcheck-dev",
})
FORBIDDEN_SECRET_KEYS = frozenset({
    "password",
    "pass",
    "passwd",
    "mqttpassword",
    "secret",
    "token",
    "apikey",
})


@dataclasses.dataclass(frozen=True)
class CartIdentity:
    hotel_id: str
    cart_id: str

    def __post_init__(self) -> None:
        if not HOTEL_ID_RE.match(self.hotel_id):
            raise ValueError(f"Invalid hotel_id: {self.hotel_id!r}")
        if not CART_ID_RE.match(self.cart_id):
            raise ValueError(f"Invalid cart_id: {self.cart_id!r}")

    @property
    def client_id(self) -> str:
        return f"h{self.hotel_id}-{self.cart_id}"

    @property
    def username(self) -> str:
        return f"cart-h{self.hotel_id}-{self.cart_id}"

    def topic(self, channel: str) -> str:
        return f"packcheck/v1/hotel/{self.hotel_id}/cart/{self.cart_id}/{channel}"


def _topic_matches(pattern: str, topic: str) -> bool:
    """MQTT wildcard matcher where `pattern` may contain `+` or `#`."""
    p_levels = pattern.split("/")
    t_levels = topic.split("/")
    pi = 0
    ti = 0
    while pi < len(p_levels):
        p = p_levels[pi]
        if p == "#":
            return True
        if ti >= len(t_levels):
            return False
        if p != "+" and p != t_levels[ti]:
            return False
        pi += 1
        ti += 1
    return ti == len(t_levels)


def _has_wildcard(topic: str) -> bool:
    return "+" in topic or "#" in topic


def load_inventory(path: pathlib.Path) -> List[CartIdentity]:
    raw = json.loads(path.read_text(encoding="utf-8-sig"))
    if not isinstance(raw, list):
        raise ValueError("Inventory JSON must be a list of {hotelId, cartId} objects")
    carts: List[CartIdentity] = []
    seen: set[Tuple[str, str]] = set()
    for entry in raw:
        if not isinstance(entry, dict):
            raise ValueError(f"Invalid inventory entry: {entry!r}")
        hotel_id = str(entry.get("hotelId", ""))
        cart_id = str(entry.get("cartId", ""))
        # Skip explicitly revoked carts so they are excluded from generated ACLs.
        if entry.get("revoked") is True:
            continue
        key = (hotel_id, cart_id)
        if key in seen:
            raise ValueError(f"Duplicate cart identity in inventory: hotel={hotel_id} cart={cart_id}")
        seen.add(key)
        carts.append(CartIdentity(hotel_id=hotel_id, cart_id=cart_id))
    return carts


def evaluate_acl(
    username: str,
    action: str,
    topic: str,
    *,
    retain: bool = False,
    allowed_carts: Sequence[CartIdentity],
) -> Tuple[bool, str]:
    """Evaluate PackCheck deny-by-default broker ACL policy.

    Returns (allowed, reason).
    """
    if action not in ("publish", "subscribe"):
        raise ValueError(f"Unsupported action: {action!r}")
    if not username or not topic:
        return False, "deny: empty username or topic"

    # 1. Block retained publishes to ANY task topic for ALL identities.
    if action == "publish" and retain and (
        _topic_matches("packcheck/v1/hotel/+/cart/+/task", topic)
        or _topic_matches("packcheck/v1/cart/+/task", topic)
    ):
        return False, "deny: retained publish on task topic is forbidden"

    # 2. Block legacy un-namespaced topics in production ACLs.
    if _topic_matches("packcheck/v1/cart/#", topic):
        return False, "deny: legacy un-namespaced topic disabled in production"

    # 3. Backend identity.
    if username == BACKEND_USER:
        if action == "subscribe":
            for ch in BACKEND_SUB_CHANNELS:
                if topic == f"packcheck/v1/hotel/+/cart/+/{ch}" or _topic_matches(
                    f"packcheck/v1/hotel/+/cart/+/{ch}", topic
                ):
                    return True, f"allow: backend subscribe {ch}"
            return False, "deny: backend subscribe not in allowlist"
        # publish
        if _has_wildcard(topic):
            return False, "deny: wildcards forbidden on publish"
        for ch in BACKEND_PUB_CHANNELS:
            if _topic_matches(f"packcheck/v1/hotel/+/cart/+/{ch}", topic):
                return True, f"allow: backend publish {ch}"
        return False, "deny: backend publish not in allowlist (ota is team-only)"

    # 4. Team OTA publisher identity.
    if username == OTA_USER:
        if action == "publish":
            if _has_wildcard(topic):
                return False, "deny: wildcards forbidden on publish"
            for ch in OTA_PUB_CHANNELS:
                if _topic_matches(f"packcheck/v1/hotel/+/cart/+/{ch}", topic):
                    return True, f"allow: ota publisher publish {ch}"
            return False, "deny: ota publisher cannot publish non-ota topics"
        for ch in OTA_SUB_CHANNELS:
            if topic == f"packcheck/v1/hotel/+/cart/+/{ch}" or _topic_matches(
                f"packcheck/v1/hotel/+/cart/+/{ch}", topic
            ):
                return True, f"allow: ota publisher subscribe {ch}"
        return False, "deny: ota publisher subscribe not in allowlist"

    # 5. Registered per-cart identities (exact topic match, zero wildcards).
    cart_map = {c.username: c for c in allowed_carts}
    cart = cart_map.get(username)
    if cart is not None:
        if _has_wildcard(topic):
            return False, "deny: carts may not use MQTT wildcards"
        channels = CART_PUB_CHANNELS if action == "publish" else CART_SUB_CHANNELS
        for ch in channels:
            if topic == cart.topic(ch):
                return True, f"allow: cart {cart.username} {action} own {ch}"
        return False, f"deny: cart {cart.username} cannot {action} {topic}"

    # 6. Default deny (shared, unknown, or revoked identities).
    return False, f"deny: unknown or revoked identity {username!r}"


def render_emqx_acl_conf(carts: Sequence[CartIdentity]) -> str:
    """Render deny-by-default EMQX 5.x acl.conf (Erlang tuple syntax)."""
    lines = [
        "%% PackCheck EMQX 5.x ACL policy (deny-by-default; first match wins).",
        "%% Generated by firmware/tools/mqtt_acl.py. Contains NO credentials.",
        "%% Identities:",
        f"%%   Backend  : username \"{BACKEND_USER}\"",
        f"%%   Team OTA : username \"{OTA_USER}\"",
        "%%   Carts    : username \"cart-h<hotelId>-<cartId>\", clientid \"h<hotelId>-<cartId>\"",
        "",
        "%% 1. Refuse retained publishes on ANY task topic for ALL identities (EMQX 5.1+).",
        '{deny, all, {publish, {retain, true}}, ["packcheck/v1/hotel/+/cart/+/task", "packcheck/v1/cart/+/task"]}.',
        "",
        "%% 2. Deny legacy un-namespaced topics in production.",
        '{deny, all, all, ["packcheck/v1/cart/#"]}.',
        "",
        f"%% 3. Backend account ({BACKEND_USER}): task/mode/floor pub, status/online/ota/state sub.",
        f'{{allow, {{user, "{BACKEND_USER}"}}, subscribe, ["packcheck/v1/hotel/+/cart/+/status", "packcheck/v1/hotel/+/cart/+/online", "packcheck/v1/hotel/+/cart/+/ota/state"]}}.',
        f'{{allow, {{user, "{BACKEND_USER}"}}, publish, ["packcheck/v1/hotel/+/cart/+/task", "packcheck/v1/hotel/+/cart/+/mode", "packcheck/v1/hotel/+/cart/+/floor"]}}.',
        f'{{deny, {{user, "{BACKEND_USER}"}}, all, ["#"]}}.',
        "",
        f"%% 4. Team OTA publisher ({OTA_USER}): sole publisher of signed OTA commands.",
        f'{{allow, {{user, "{OTA_USER}"}}, publish, ["packcheck/v1/hotel/+/cart/+/ota"]}}.',
        f'{{allow, {{user, "{OTA_USER}"}}, subscribe, ["packcheck/v1/hotel/+/cart/+/ota/state", "packcheck/v1/hotel/+/cart/+/online"]}}.',
        f'{{deny, {{user, "{OTA_USER}"}}, all, ["#"]}}.',
        "",
        "%% 5. Per-cart isolated rules (pub: status/online/ota/state, sub: task/mode/ota).",
    ]
    for c in carts:
        pub_topics = ", ".join(f'{{eq, "{c.topic(ch)}"}}' for ch in CART_PUB_CHANNELS)
        sub_topics = ", ".join(f'{{eq, "{c.topic(ch)}"}}' for ch in CART_SUB_CHANNELS)
        lines.extend([
            f'{{allow, {{user, "{c.username}"}}, publish, [{pub_topics}]}}.',
            f'{{allow, {{user, "{c.username}"}}, subscribe, [{sub_topics}]}}.',
            f'{{deny, {{user, "{c.username}"}}, all, ["#"]}}.',
        ])
    lines.extend([
        "",
        "%% 6. Default deny for shared, unknown, or revoked identities.",
        "{deny, all}.",
    ])
    return "\n".join(lines) + "\n"


def render_emqx_json_rules(carts: Sequence[CartIdentity]) -> List[dict[str, Any]]:
    """Render EMQX 5.x built-in authorization JSON rules (first match wins)."""
    rules: List[dict[str, Any]] = [
        {
            "permission": "deny",
            "action": "publish",
            "retain": True,
            "topic": "packcheck/v1/hotel/+/cart/+/task",
        },
        {
            "permission": "deny",
            "action": "publish",
            "retain": True,
            "topic": "packcheck/v1/cart/+/task",
        },
        {
            "permission": "deny",
            "action": "all",
            "topic": "packcheck/v1/cart/#",
        },
    ]
    for ch in BACKEND_SUB_CHANNELS:
        rules.append({
            "username": BACKEND_USER,
            "permission": "allow",
            "action": "subscribe",
            "topic": f"packcheck/v1/hotel/+/cart/+/{ch}",
        })
    for ch in BACKEND_PUB_CHANNELS:
        rules.append({
            "username": BACKEND_USER,
            "permission": "allow",
            "action": "publish",
            "topic": f"packcheck/v1/hotel/+/cart/+/{ch}",
        })
    rules.append({"username": BACKEND_USER, "permission": "deny", "action": "all", "topic": "#"})

    for ch in OTA_PUB_CHANNELS:
        rules.append({
            "username": OTA_USER,
            "permission": "allow",
            "action": "publish",
            "topic": f"packcheck/v1/hotel/+/cart/+/{ch}",
        })
    for ch in OTA_SUB_CHANNELS:
        rules.append({
            "username": OTA_USER,
            "permission": "allow",
            "action": "subscribe",
            "topic": f"packcheck/v1/hotel/+/cart/+/{ch}",
        })
    rules.append({"username": OTA_USER, "permission": "deny", "action": "all", "topic": "#"})

    for c in carts:
        for ch in CART_PUB_CHANNELS:
            rules.append({
                "username": c.username,
                "permission": "allow",
                "action": "publish",
                "topic": f"eq {c.topic(ch)}",
            })
        for ch in CART_SUB_CHANNELS:
            rules.append({
                "username": c.username,
                "permission": "allow",
                "action": "subscribe",
                "topic": f"eq {c.topic(ch)}",
            })
        rules.append({"username": c.username, "permission": "deny", "action": "all", "topic": "#"})

    rules.append({"permission": "deny", "action": "all", "topic": "#"})
    return rules


def render_mosquitto_acl(carts: Sequence[CartIdentity]) -> str:
    """Render Mosquitto acl_file (note: retain-flag denial requires EMQX 5.1+ or plugin)."""
    lines = [
        "# PackCheck Mosquitto acl_file (contains NO credentials).",
        "# Generated by firmware/tools/mqtt_acl.py.",
        "# NOTE: Mosquitto acl_file cannot match the MQTT retain flag alone.",
        "# In production use EMQX 5.1+ (or a Mosquitto auth plugin) to enforce",
        "# broker-side denial of retained publishes to .../task.",
        "",
        f"user {BACKEND_USER}",
    ]
    for ch in BACKEND_SUB_CHANNELS:
        lines.append(f"topic read packcheck/v1/hotel/+/cart/+/{ch}")
    for ch in BACKEND_PUB_CHANNELS:
        lines.append(f"topic write packcheck/v1/hotel/+/cart/+/{ch}")
    lines.extend(["", f"user {OTA_USER}"])
    for ch in OTA_PUB_CHANNELS:
        lines.append(f"topic write packcheck/v1/hotel/+/cart/+/{ch}")
    for ch in OTA_SUB_CHANNELS:
        lines.append(f"topic read packcheck/v1/hotel/+/cart/+/{ch}")
    for c in carts:
        lines.extend(["", f"user {c.username}"])
        for ch in CART_PUB_CHANNELS:
            lines.append(f"topic write {c.topic(ch)}")
        for ch in CART_SUB_CHANNELS:
            lines.append(f"topic read {c.topic(ch)}")
    return "\n".join(lines) + "\n"


def validate_production_config(cfg: dict[str, Any]) -> List[str]:
    """Return violations for a non-secret deployment config descriptor."""
    errors: List[str] = []
    if "allowSharedCredentials" in cfg:
        errors.append("allowSharedCredentials is no longer supported; remove it")
    if cfg.get("legacyTopicsEnabled") is True:
        errors.append("legacyTopicsEnabled must be false in production")
    broker = str(cfg.get("broker", "")).strip()
    if not broker:
        errors.append("broker must be configured")
    backend_user = str(cfg.get("backendUsername", "")).strip()
    norm_backend = backend_user.lower()
    if not backend_user:
        errors.append("backendUsername must be set to a dedicated backend identity")
    elif norm_backend.startswith("cart-"):
        errors.append(f"backendUsername {backend_user!r} must not use a per-cart identity (cart-*)")
    elif norm_backend in SHARED_DEV_USERNAMES:
        errors.append(f"shared/dev backendUsername {backend_user!r} is forbidden in production")
    ota_user = str(cfg.get("otaUsername", OTA_USER)).strip()
    norm_ota = ota_user.lower()
    if norm_ota.startswith("cart-") or norm_ota in SHARED_DEV_USERNAMES:
        errors.append(f"otaUsername {ota_user!r} must be a dedicated team identity")

    def _scan_secrets(obj: Any, path: str) -> None:
        if isinstance(obj, dict):
            for k, v in obj.items():
                if str(k).lower().replace("_", "").replace("-", "") in FORBIDDEN_SECRET_KEYS:
                    errors.append(f"live secret key {k!r} found at {path}")
                _scan_secrets(v, f"{path}.{k}")
        elif isinstance(obj, list):
            for i, item in enumerate(obj):
                _scan_secrets(item, f"{path}[{i}]")

    _scan_secrets(cfg, "config")
    return errors


def run_policy_matrix(
    cart_a: CartIdentity,
    cart_b_same_hotel: CartIdentity,
    cart_c_other_hotel: CartIdentity,
    revoked_cart: CartIdentity,
) -> dict[str, Any]:
    """Run exhaustive positive & negative ACL acceptance checks."""
    allowed = [cart_a, cart_b_same_hotel, cart_c_other_hotel]
    cases: List[Tuple[str, str, str, str, bool, bool]] = [
        # (description, username, action, topic, retain, expected_allow)
        # Cart A allowed own topics
        ("cart A pub own status", cart_a.username, "publish", cart_a.topic("status"), False, True),
        ("cart A pub own online (retained)", cart_a.username, "publish", cart_a.topic("online"), True, True),
        ("cart A pub own ota/state (retained)", cart_a.username, "publish", cart_a.topic("ota/state"), True, True),
        ("cart A sub own task", cart_a.username, "subscribe", cart_a.topic("task"), False, True),
        ("cart A sub own mode", cart_a.username, "subscribe", cart_a.topic("mode"), False, True),
        ("cart A sub own ota", cart_a.username, "subscribe", cart_a.topic("ota"), False, True),
        # Cart A denied wrong actions on own topics
        ("cart A denied pub own task", cart_a.username, "publish", cart_a.topic("task"), False, False),
        ("cart A denied pub own mode", cart_a.username, "publish", cart_a.topic("mode"), False, False),
        ("cart A denied pub own ota", cart_a.username, "publish", cart_a.topic("ota"), False, False),
        ("cart A denied pub own floor", cart_a.username, "publish", cart_a.topic("floor"), False, False),
        ("cart A denied sub own status", cart_a.username, "subscribe", cart_a.topic("status"), False, False),
        # Cross-cart same hotel denials (every channel, both publish & subscribe)
        ("cart A denied pub cart B status", cart_a.username, "publish", cart_b_same_hotel.topic("status"), False, False),
        ("cart A denied sub cart B status", cart_a.username, "subscribe", cart_b_same_hotel.topic("status"), False, False),
        ("cart A denied pub cart B online", cart_a.username, "publish", cart_b_same_hotel.topic("online"), False, False),
        ("cart A denied sub cart B online", cart_a.username, "subscribe", cart_b_same_hotel.topic("online"), False, False),
        ("cart A denied pub cart B ota/state", cart_a.username, "publish", cart_b_same_hotel.topic("ota/state"), False, False),
        ("cart A denied sub cart B ota/state", cart_a.username, "subscribe", cart_b_same_hotel.topic("ota/state"), False, False),
        ("cart A denied pub cart B task", cart_a.username, "publish", cart_b_same_hotel.topic("task"), False, False),
        ("cart A denied sub cart B task", cart_a.username, "subscribe", cart_b_same_hotel.topic("task"), False, False),
        ("cart A denied pub cart B mode", cart_a.username, "publish", cart_b_same_hotel.topic("mode"), False, False),
        ("cart A denied sub cart B mode", cart_a.username, "subscribe", cart_b_same_hotel.topic("mode"), False, False),
        ("cart A denied pub cart B ota", cart_a.username, "publish", cart_b_same_hotel.topic("ota"), False, False),
        ("cart A denied sub cart B ota", cart_a.username, "subscribe", cart_b_same_hotel.topic("ota"), False, False),
        # Cross-hotel same cartId denials
        ("cart A denied pub hotel 2 same cartId status", cart_a.username, "publish", cart_c_other_hotel.topic("status"), False, False),
        ("cart A denied sub hotel 2 same cartId status", cart_a.username, "subscribe", cart_c_other_hotel.topic("status"), False, False),
        ("cart A denied pub hotel 2 same cartId online", cart_a.username, "publish", cart_c_other_hotel.topic("online"), False, False),
        ("cart A denied sub hotel 2 same cartId online", cart_a.username, "subscribe", cart_c_other_hotel.topic("online"), False, False),
        ("cart A denied pub hotel 2 same cartId ota/state", cart_a.username, "publish", cart_c_other_hotel.topic("ota/state"), False, False),
        ("cart A denied sub hotel 2 same cartId ota/state", cart_a.username, "subscribe", cart_c_other_hotel.topic("ota/state"), False, False),
        ("cart A denied pub hotel 2 same cartId task", cart_a.username, "publish", cart_c_other_hotel.topic("task"), False, False),
        ("cart A denied sub hotel 2 same cartId task", cart_a.username, "subscribe", cart_c_other_hotel.topic("task"), False, False),
        ("cart A denied pub hotel 2 same cartId mode", cart_a.username, "publish", cart_c_other_hotel.topic("mode"), False, False),
        ("cart A denied sub hotel 2 same cartId mode", cart_a.username, "subscribe", cart_c_other_hotel.topic("mode"), False, False),
        ("cart A denied pub hotel 2 same cartId ota", cart_a.username, "publish", cart_c_other_hotel.topic("ota"), False, False),
        ("cart A denied sub hotel 2 same cartId ota", cart_a.username, "subscribe", cart_c_other_hotel.topic("ota"), False, False),
        # Wildcard & legacy escape denials
        ("cart A denied wildcard sub #", cart_a.username, "subscribe", "packcheck/v1/hotel/+/cart/+/task", False, False),
        ("cart A denied own-hotel wildcard", cart_a.username, "subscribe", f"packcheck/v1/hotel/{cart_a.hotel_id}/cart/+/task", False, False),
        ("cart A denied legacy topic", cart_a.username, "publish", f"packcheck/v1/cart/{cart_a.cart_id}/status", False, False),
        # Backend access & restrictions
        ("backend sub +/status", BACKEND_USER, "subscribe", "packcheck/v1/hotel/+/cart/+/status", False, True),
        ("backend sub +/online", BACKEND_USER, "subscribe", "packcheck/v1/hotel/+/cart/+/online", False, True),
        ("backend sub +/ota/state", BACKEND_USER, "subscribe", "packcheck/v1/hotel/+/cart/+/ota/state", False, True),
        ("backend pub non-retained task", BACKEND_USER, "publish", cart_a.topic("task"), False, True),
        ("backend denied retained task", BACKEND_USER, "publish", cart_a.topic("task"), True, False),
        ("backend pub retained mode", BACKEND_USER, "publish", cart_a.topic("mode"), True, True),
        ("backend denied pub ota", BACKEND_USER, "publish", cart_a.topic("ota"), False, False),
        # Team OTA publisher
        ("ota user pub ota", OTA_USER, "publish", cart_a.topic("ota"), True, True),
        ("ota user sub +/ota/state", OTA_USER, "subscribe", "packcheck/v1/hotel/+/cart/+/ota/state", False, True),
        ("ota user denied pub task", OTA_USER, "publish", cart_a.topic("task"), False, False),
        ("ota user denied retained task", OTA_USER, "publish", cart_a.topic("task"), True, False),
        # Revoked & shared credentials denied
        ("revoked cart denied pub status", revoked_cart.username, "publish", revoked_cart.topic("status"), False, False),
        ("revoked cart denied sub task", revoked_cart.username, "subscribe", revoked_cart.topic("task"), False, False),
        ("shared user denied pub status", "shared", "publish", cart_a.topic("status"), False, False),
        ("shared user denied pub ota", "shared", "publish", cart_a.topic("ota"), False, False),
    ]

    results = []
    failed = 0
    for desc, user, action, topic, retain, expected in cases:
        actual, reason = evaluate_acl(user, action, topic, retain=retain, allowed_carts=allowed)
        passed = actual == expected
        if not passed:
            failed += 1
        results.append({
            "case": desc,
            "username": user,
            "action": action,
            "topic": topic,
            "retain": retain,
            "expected_allow": expected,
            "actual_allow": actual,
            "passed": passed,
            "reason": reason,
        })
    return {
        "total": len(cases),
        "failed": failed,
        "overall": "PASS" if failed == 0 else "FAIL",
        "results": results,
    }


def render_broker_checklist_script() -> str:
    """Emit a secret-free live mosquitto_pub/mosquitto_sub acceptance script."""
    return """#!/usr/bin/env bash
# PackCheck live broker ACL acceptance checklist (NO credentials embedded).
# Export env vars before running against your staging EMQX 5.1+ broker:
#   MQTT_BROKER=broker.example
#   MQTT_PORT=8883
#   CART_A_USER=cart-h1-CRT-01  CART_A_PASS=...  CART_A_CLIENT=h1-CRT-01
#   CART_B_USER=cart-h1-CRT-02  CART_B_PASS=...  CART_B_CLIENT=h1-CRT-02
#   REVOKED_USER=cart-h1-CRT-99 REVOKED_PASS=... REVOKED_CLIENT=h1-CRT-99
#   BACKEND_USER=packcheck-backend  BACKEND_PASS=...
#   OTA_USER=packcheck-ota          OTA_PASS=...
set -uo pipefail

BROKER="${MQTT_BROKER:?set MQTT_BROKER}"
PORT="${MQTT_PORT:-8883}"
: "${CART_A_USER:?set CART_A_USER}"
: "${CART_A_PASS:?set CART_A_PASS}"
: "${CART_A_CLIENT:?set CART_A_CLIENT}"
: "${CART_B_USER:?set CART_B_USER}"
: "${CART_B_PASS:?set CART_B_PASS}"
: "${CART_B_CLIENT:?set CART_B_CLIENT}"
: "${REVOKED_USER:?set REVOKED_USER}"
: "${REVOKED_PASS:?set REVOKED_PASS}"
: "${REVOKED_CLIENT:?set REVOKED_CLIENT}"
: "${BACKEND_USER:?set BACKEND_USER}"
: "${BACKEND_PASS:?set BACKEND_PASS}"
: "${OTA_USER:?set OTA_USER}"
: "${OTA_PASS:?set OTA_PASS}"
TLS=(--capath /etc/ssl/certs -h "$BROKER" -p "$PORT" -V mqttv5 -q 1)

expect_pub_denied() {
  local label="$1"; shift
  local output
  output=$("$@" -d 2>&1)
  if grep -Eiq 'PUBACK.*(RC: ?135|not authorized|not authorised)' <<<"$output"; then
    echo "PASS (broker denied publish): $label"
  else
    echo "FAIL (expected explicit broker PUBACK authorization denial): $label"; exit 1
  fi
}
expect_sub_denied() {
  local label="$1"; shift
  local output status
  output=$("$@" -d 2>&1)
  status=$?
  if grep -Eiq 'SUBACK.*(RC: ?135|not authorized|not authorised)' <<<"$output"; then
    echo "PASS (broker denied subscription): $label"
  else
    echo "FAIL (expected explicit broker SUBACK authorization denial): $label (exit $status)"; exit 1
  fi
}
expect_sub_allowed() {
  local label="$1"; shift
  local output status
  output=$("$@" -d 2>&1)
  status=$?
  if [[ "$status" -eq 0 ]] && grep -Eiq 'SUBACK.*RC: ?[012]([^0-9]|$)' <<<"$output"; then
    echo "PASS (broker allowed subscription): $label"
  else
    echo "FAIL (expected successful broker SUBACK): $label (exit $status)"; exit 1
  fi
}
expect_auth_denied() {
  local label="$1"; shift
  local output
  output=$("$@" -d 2>&1)
  if grep -Eiq 'CONNACK.*(134|135|not authorized|not authorised)' <<<"$output"; then
    echo "PASS (broker rejected authentication): $label"
  else
    echo "FAIL (expected explicit broker authentication rejection): $label"; exit 1
  fi
}
expect_pub_allowed() {
  local label="$1"; shift
  if "$@" >/dev/null 2>&1; then
    echo "PASS (allowed): $label"
  else
    echo "FAIL (unexpectedly denied): $label"; exit 1
  fi
}

# Cart A and B retain their own permitted publish and subscribe access.
expect_pub_allowed "cart A pub own status" mosquitto_pub "${TLS[@]}" -i "$CART_A_CLIENT" -u "$CART_A_USER" -P "$CART_A_PASS" -t "packcheck/v1/hotel/1/cart/CRT-01/status" -m '{"taskStatus":"IDLE"}'
expect_sub_allowed "cart A sub own task" mosquitto_sub "${TLS[@]}" -i "$CART_A_CLIENT" -u "$CART_A_USER" -P "$CART_A_PASS" -t "packcheck/v1/hotel/1/cart/CRT-01/task" -E
expect_sub_allowed "cart A sub own mode" mosquitto_sub "${TLS[@]}" -i "$CART_A_CLIENT" -u "$CART_A_USER" -P "$CART_A_PASS" -t "packcheck/v1/hotel/1/cart/CRT-01/mode" -E
expect_sub_allowed "cart A sub own ota" mosquitto_sub "${TLS[@]}" -i "$CART_A_CLIENT" -u "$CART_A_USER" -P "$CART_A_PASS" -t "packcheck/v1/hotel/1/cart/CRT-01/ota" -E
expect_pub_allowed "cart B pub own status" mosquitto_pub "${TLS[@]}" -i "$CART_B_CLIENT" -u "$CART_B_USER" -P "$CART_B_PASS" -t "packcheck/v1/hotel/1/cart/CRT-02/status" -m '{"taskStatus":"IDLE"}'
expect_sub_allowed "cart B sub own task" mosquitto_sub "${TLS[@]}" -i "$CART_B_CLIENT" -u "$CART_B_USER" -P "$CART_B_PASS" -t "packcheck/v1/hotel/1/cart/CRT-02/task" -E

# These tests require an explicit broker PUBACK authorization failure, not a generic command failure.
expect_pub_denied "cart A pub cart B status" mosquitto_pub "${TLS[@]}" -i "$CART_A_CLIENT" -u "$CART_A_USER" -P "$CART_A_PASS" -t "packcheck/v1/hotel/1/cart/CRT-02/status" -m '{"taskStatus":"IDLE"}'
expect_pub_denied "cart A pub hotel 2 CRT-01 status" mosquitto_pub "${TLS[@]}" -i "$CART_A_CLIENT" -u "$CART_A_USER" -P "$CART_A_PASS" -t "packcheck/v1/hotel/2/cart/CRT-01/status" -m '{"taskStatus":"IDLE"}'
expect_pub_denied "cart A pub own ota" mosquitto_pub "${TLS[@]}" -i "$CART_A_CLIENT" -u "$CART_A_USER" -P "$CART_A_PASS" -t "packcheck/v1/hotel/1/cart/CRT-01/ota" -m '{}'
expect_pub_denied "cart A pub own task" mosquitto_pub "${TLS[@]}" -i "$CART_A_CLIENT" -u "$CART_A_USER" -P "$CART_A_PASS" -t "packcheck/v1/hotel/1/cart/CRT-01/task" -m '{}'
# Cart A cannot subscribe to Cart B topics or wildcard filters spanning carts.
expect_sub_denied "cart A sub cart B status" mosquitto_sub "${TLS[@]}" -i "$CART_A_CLIENT" -u "$CART_A_USER" -P "$CART_A_PASS" -t "packcheck/v1/hotel/1/cart/CRT-02/status" -E
expect_sub_denied "cart A sub cart B task" mosquitto_sub "${TLS[@]}" -i "$CART_A_CLIENT" -u "$CART_A_USER" -P "$CART_A_PASS" -t "packcheck/v1/hotel/1/cart/CRT-02/task" -E
expect_sub_denied "cart A sub wildcard status" mosquitto_sub "${TLS[@]}" -i "$CART_A_CLIENT" -u "$CART_A_USER" -P "$CART_A_PASS" -t "packcheck/v1/hotel/+/cart/+/status" -E
expect_sub_denied "cart A sub wildcard task" mosquitto_sub "${TLS[@]}" -i "$CART_A_CLIENT" -u "$CART_A_USER" -P "$CART_A_PASS" -t "packcheck/v1/hotel/+/cart/+/task" -E
# Retained task publishes are explicitly denied.
expect_pub_denied "backend pub RETAINED task" mosquitto_pub "${TLS[@]}" -u "$BACKEND_USER" -P "$BACKEND_PASS" -r -t "packcheck/v1/hotel/1/cart/CRT-01/task" -m '{"taskId":"RET-TEST"}'
expect_pub_allowed "backend pub non-retained task" mosquitto_pub "${TLS[@]}" -u "$BACKEND_USER" -P "$BACKEND_PASS" -t "packcheck/v1/hotel/1/cart/CRT-01/task" -m '{"taskId":"ACL-TEST","action":"cancel"}'
expect_pub_denied "backend pub ota" mosquitto_pub "${TLS[@]}" -u "$BACKEND_USER" -P "$BACKEND_PASS" -t "packcheck/v1/hotel/1/cart/CRT-01/ota" -m '{}'
expect_pub_allowed "ota user pub ota" mosquitto_pub "${TLS[@]}" -u "$OTA_USER" -P "$OTA_PASS" -t "packcheck/v1/hotel/1/cart/CRT-01/ota" -m '{"version":"0.0.0","url":"invalid"}'
expect_pub_denied "ota user pub task" mosquitto_pub "${TLS[@]}" -u "$OTA_USER" -P "$OTA_PASS" -t "packcheck/v1/hotel/1/cart/CRT-01/task" -m '{}'
# A revoked identity must fail the MQTT 5 CONNACK authentication check.
expect_auth_denied "revoked cart authentication" mosquitto_pub "${TLS[@]}" -i "$REVOKED_CLIENT" -u "$REVOKED_USER" -P "$REVOKED_PASS" -t "packcheck/v1/hotel/1/cart/CRT-99/status" -m '{"taskStatus":"IDLE"}'
echo "All live broker ACL checks passed."
"""


def cmd_generate(args: argparse.Namespace) -> int:
    carts = load_inventory(pathlib.Path(args.inventory))
    out_dir = pathlib.Path(args.output_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    (out_dir / "emqx-acl.conf").write_text(render_emqx_acl_conf(carts), encoding="utf-8")
    (out_dir / "emqx-rules.json").write_text(
        json.dumps(render_emqx_json_rules(carts), indent=2) + "\n", encoding="utf-8"
    )
    (out_dir / "mosquitto.acl").write_text(render_mosquitto_acl(carts), encoding="utf-8")
    print(f"Generated ACL artifacts for {len(carts)} active cart(s) in {out_dir}")
    return 0


def cmd_verify(args: argparse.Namespace) -> int:
    report = run_policy_matrix(
        CartIdentity("1", "CRT-01"),
        CartIdentity("1", "CRT-02"),
        CartIdentity("2", "CRT-01"),
        CartIdentity("1", "CRT-REVOKED"),
    )
    if args.json_out:
        pathlib.Path(args.json_out).write_text(
            json.dumps(report, indent=2) + "\n", encoding="utf-8"
        )
    for r in report["results"]:
        tag = "PASS" if r["passed"] else "FAIL"
        print(f"[{tag}] {r['case']} -> {'ALLOW' if r['actual_allow'] else 'DENY'} ({r['reason']})")
    print(f"\nOverall: {report['overall']} ({report['total'] - report['failed']}/{report['total']} passed)")
    return 0 if report["failed"] == 0 else 1


def cmd_checklist(_: argparse.Namespace) -> int:
    print(render_broker_checklist_script())
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    gen = sub.add_parser("generate", help="Generate EMQX and Mosquitto ACL files")
    gen.add_argument("--inventory", required=True, help="JSON list of {hotelId, cartId}")
    gen.add_argument("--output-dir", required=True, help="Output directory")
    gen.set_defaults(func=cmd_generate)

    ver = sub.add_parser("verify", help="Run automated positive/negative ACL policy checks")
    ver.add_argument("--json-out", default=None)
    ver.set_defaults(func=cmd_verify)

    chk = sub.add_parser("checklist", help="Print secret-free live broker ACL test script")
    chk.set_defaults(func=cmd_checklist)
    return parser


def main(argv: Optional[Sequence[str]] = None) -> int:
    args = build_parser().parse_args(argv)
    return int(args.func(args))


if __name__ == "__main__":
    raise SystemExit(main())
