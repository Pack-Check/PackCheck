"""Automated positive and negative MQTT ACL policy tests (stdlib unittest)."""

from __future__ import annotations

import json
import pathlib
import sys
import tempfile
import unittest

TOOLS_DIR = pathlib.Path(__file__).resolve().parents[2] / "tools"
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

import mqtt_acl  # noqa: E402


class MqttAclPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.cart_a = mqtt_acl.CartIdentity("1", "CRT-01")
        self.cart_b = mqtt_acl.CartIdentity("1", "CRT-02")
        self.cart_c = mqtt_acl.CartIdentity("2", "CRT-01")
        self.revoked = mqtt_acl.CartIdentity("1", "CRT-99")
        self.active = [self.cart_a, self.cart_b, self.cart_c]

    def test_deterministic_identity_naming(self) -> None:
        self.assertEqual(self.cart_a.client_id, "h1-CRT-01")
        self.assertEqual(self.cart_a.username, "cart-h1-CRT-01")
        self.assertEqual(self.cart_c.username, "cart-h2-CRT-01")
        self.assertNotEqual(self.cart_a.username, self.cart_c.username)

    def test_full_positive_and_negative_matrix_passes(self) -> None:
        report = mqtt_acl.run_policy_matrix(
            self.cart_a, self.cart_b, self.cart_c, self.revoked
        )
        self.assertEqual(report["overall"], "PASS")
        self.assertEqual(report["failed"], 0)
        self.assertGreaterEqual(report["total"], 35)

    def test_revoking_one_cart_does_not_affect_unrelated_carts(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            inv_path = pathlib.Path(tmp) / "inventory.json"
            inv_path.write_text(
                json.dumps([
                    {"hotelId": "1", "cartId": "CRT-01", "revoked": False},
                    {"hotelId": "1", "cartId": "CRT-02", "revoked": True},
                    {"hotelId": "2", "cartId": "CRT-01"},
                ]),
                encoding="utf-8",
            )
            carts = mqtt_acl.load_inventory(inv_path)
            self.assertEqual([c.username for c in carts], ["cart-h1-CRT-01", "cart-h2-CRT-01"])

            ok_a, _ = mqtt_acl.evaluate_acl(
                "cart-h1-CRT-01", "publish", "packcheck/v1/hotel/1/cart/CRT-01/status", allowed_carts=carts
            )
            ok_b, _ = mqtt_acl.evaluate_acl(
                "cart-h1-CRT-02", "publish", "packcheck/v1/hotel/1/cart/CRT-02/status", allowed_carts=carts
            )
            ok_c, _ = mqtt_acl.evaluate_acl(
                "cart-h2-CRT-01", "subscribe", "packcheck/v1/hotel/2/cart/CRT-01/task", allowed_carts=carts
            )
            self.assertTrue(ok_a)
            self.assertFalse(ok_b)
            self.assertTrue(ok_c)

    def test_generated_emqx_and_mosquitto_artifacts_are_deny_by_default_and_secret_free(self) -> None:
        emqx_conf = mqtt_acl.render_emqx_acl_conf(self.active)
        emqx_json = mqtt_acl.render_emqx_json_rules(self.active)
        mosq_acl = mqtt_acl.render_mosquitto_acl(self.active)

        # Retain-deny must come before any allow rule in EMQX config
        self.assertLess(emqx_conf.index("{deny, all, {publish, {retain, true}}"), emqx_conf.index("{allow,"))
        self.assertTrue(emqx_conf.strip().endswith("{deny, all}."))
        self.assertEqual(emqx_json[0]["permission"], "deny")
        self.assertTrue(emqx_json[0]["retain"])
        self.assertEqual(emqx_json[-1], {"permission": "deny", "action": "all", "topic": "#"})

        # Exact per-cart topics present and no password fields emitted
        self.assertIn("cart-h1-CRT-01", mosq_acl)
        self.assertIn("topic write packcheck/v1/hotel/1/cart/CRT-01/ota/state", mosq_acl)
        self.assertIn("topic read packcheck/v1/hotel/1/cart/CRT-01/ota", mosq_acl)
        self.assertNotIn("topic write packcheck/v1/hotel/1/cart/CRT-01/ota\n", mosq_acl)
        self.assertNotIn("password", emqx_conf.lower())
        self.assertNotIn("password", json.dumps(emqx_json).lower())
        self.assertNotIn("password", mosq_acl.lower())

    def test_invalid_identifiers_rejected(self) -> None:
        with self.assertRaises(ValueError):
            mqtt_acl.CartIdentity("0", "CRT-01")
        with self.assertRaises(ValueError):
            mqtt_acl.CartIdentity("1", "CRT/01")
        with self.assertRaises(ValueError):
            mqtt_acl.CartIdentity("1", "CRT+01")


if __name__ == "__main__":
    unittest.main(verbosity=2)
