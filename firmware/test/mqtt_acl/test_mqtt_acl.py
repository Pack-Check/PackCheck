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

    def test_production_config_rejects_shared_dev_credentials_and_secrets(self) -> None:
        valid_prod = {
            "broker": "cluster.emqxsl.com",
            "backendUsername": "packcheck-backend",
            "otaUsername": "packcheck-ota",
            "legacyTopicsEnabled": False,
        }
        self.assertEqual(mqtt_acl.validate_production_config(valid_prod), [])

        for broker in ("cluster.emqxsl.com", "localhost"):
            for shared_user in ("shared", "shared-dev", "dev", "test", "packcheck-dev"):
                bad = dict(valid_prod, broker=broker, backendUsername=shared_user)
                self.assertTrue(mqtt_acl.validate_production_config(bad), (broker, shared_user))
        self.assertTrue(
            mqtt_acl.validate_production_config(dict(valid_prod, backendUsername="cart-h1-CRT-01"))
        )
        for setting in (True, False):
            self.assertTrue(
                mqtt_acl.validate_production_config(
                    dict(valid_prod, allowSharedCredentials=setting)
                )
            )
        self.assertTrue(
            mqtt_acl.validate_production_config(dict(valid_prod, legacyTopicsEnabled=True))
        )
        self.assertTrue(
            mqtt_acl.validate_production_config(dict(valid_prod, mqttPassword="never-commit-this"))
        )

    def test_live_broker_checklist_checks_explicit_denials_and_revocation(self) -> None:
        script = mqtt_acl.render_broker_checklist_script()
        self.assertIn("expect_pub_denied", script)
        self.assertIn("expect_sub_denied", script)
        self.assertIn("expect_auth_denied", script)
        self.assertNotIn("expect_fail()", script)
        self.assertIn("expected explicit broker PUBACK authorization denial", script)
        self.assertIn("expected explicit broker SUBACK authorization denial", script)
        self.assertIn("PUBACK.*(RC: ?135", script)
        self.assertIn("SUBACK.*(RC: ?135", script)
        self.assertIn("CONNACK.*(134|135", script)
        self.assertIn("cart A sub cart B status", script)
        self.assertIn("cart A sub cart B task", script)
        self.assertIn("cart A sub wildcard status", script)
        self.assertIn("cart A sub wildcard task", script)
        self.assertIn("revoked cart authentication", script)
        self.assertIn("cart A sub own task", script)
        self.assertIn("cart B sub own task", script)

    def test_all_cross_cart_channels_are_denied_for_publish_and_subscribe(self) -> None:
        for other in (self.cart_b, self.cart_c):
            for channel in ("task", "mode", "status", "online", "ota/state", "ota"):
                for action in ("publish", "subscribe"):
                    allowed, _ = mqtt_acl.evaluate_acl(
                        self.cart_a.username,
                        action,
                        other.topic(channel),
                        allowed_carts=self.active,
                    )
                    self.assertFalse(allowed, f"expected deny: {action} {other.topic(channel)}")


if __name__ == "__main__":
    unittest.main(verbosity=2)
