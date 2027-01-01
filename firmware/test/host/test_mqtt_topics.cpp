// logic/mqtt_topics.h: used by mqtt_link, cart_config
#include "check.h"
#include "logic/mqtt_topics.h"

#include <cstring>

TEST(hotel_id_validation)
{
    CHECK(logic::valid_hotel_id("1"));
    CHECK(logic::valid_hotel_id("42"));
    CHECK(logic::valid_hotel_id("1234567890123456789"));

    CHECK(!logic::valid_hotel_id(nullptr));
    CHECK(!logic::valid_hotel_id(""));
    CHECK(!logic::valid_hotel_id("0"));
    CHECK(!logic::valid_hotel_id("01"));
    CHECK(!logic::valid_hotel_id("-1"));
    CHECK(!logic::valid_hotel_id("hotel1"));
    CHECK(!logic::valid_hotel_id("1/2"));
    CHECK(!logic::valid_hotel_id("+"));
    CHECK(!logic::valid_hotel_id("#"));
    CHECK(!logic::valid_hotel_id("1 2"));
    CHECK(!logic::valid_hotel_id("12345678901234567890")); // 20 digits exceeds limit
}

TEST(cart_id_validation)
{
    CHECK(logic::valid_cart_id("CRT-01"));
    CHECK(logic::valid_cart_id("crt_10"));
    CHECK(logic::valid_cart_id("CRT012026"));

    CHECK(!logic::valid_cart_id(nullptr));
    CHECK(!logic::valid_cart_id(""));
    CHECK(!logic::valid_cart_id("CRT/01"));
    CHECK(!logic::valid_cart_id("CRT+01"));
    CHECK(!logic::valid_cart_id("CRT#01"));
    CHECK(!logic::valid_cart_id("CRT 01"));
    CHECK(!logic::valid_cart_id("ABCDEFGHIJKLMNOPQRSTUVWXYZ123456")); // 32 chars
}

TEST(hotel_scoped_topics_built_correctly)
{
    char topic[logic::MQTT_TOPIC_SIZE];

    CHECK(logic::build_cart_topic(topic, sizeof topic, "7", "CRT-01", "status"));
    CHECK_EQ(std::strcmp(topic, "packcheck/v1/hotel/7/cart/CRT-01/status"), 0);

    CHECK(logic::build_cart_topic(topic, sizeof topic, "7", "CRT-01", "task"));
    CHECK_EQ(std::strcmp(topic, "packcheck/v1/hotel/7/cart/CRT-01/task"), 0);

    CHECK(logic::build_cart_topic(topic, sizeof topic, "7", "CRT-01", "floor"));
    CHECK_EQ(std::strcmp(topic, "packcheck/v1/hotel/7/cart/CRT-01/floor"), 0);

    CHECK(logic::build_cart_topic(topic, sizeof topic, "7", "CRT-01", "mode"));
    CHECK_EQ(std::strcmp(topic, "packcheck/v1/hotel/7/cart/CRT-01/mode"), 0);

    CHECK(logic::build_cart_topic(topic, sizeof topic, "7", "CRT-01", "online"));
    CHECK_EQ(std::strcmp(topic, "packcheck/v1/hotel/7/cart/CRT-01/online"), 0);

    CHECK(logic::build_cart_topic(topic, sizeof topic, "7", "CRT-01", "ota"));
    CHECK_EQ(std::strcmp(topic, "packcheck/v1/hotel/7/cart/CRT-01/ota"), 0);

    CHECK(logic::build_cart_topic(topic, sizeof topic, "7", "CRT-01", "ota/state"));
    CHECK_EQ(std::strcmp(topic, "packcheck/v1/hotel/7/cart/CRT-01/ota/state"), 0);
}

TEST(same_cart_id_in_different_hotels_has_distinct_topics_and_client_ids)
{
    char t1[logic::MQTT_TOPIC_SIZE], t2[logic::MQTT_TOPIC_SIZE];
    char c1[logic::MQTT_CLIENT_SIZE], c2[logic::MQTT_CLIENT_SIZE];

    CHECK(logic::build_cart_topic(t1, sizeof t1, "1", "CRT-01", "status"));
    CHECK(logic::build_cart_topic(t2, sizeof t2, "2", "CRT-01", "status"));
    CHECK(std::strcmp(t1, t2) != 0);

    CHECK(logic::build_mqtt_client_id(c1, sizeof c1, "1", "CRT-01"));
    CHECK(logic::build_mqtt_client_id(c2, sizeof c2, "2", "CRT-01"));
    CHECK_EQ(std::strcmp(c1, "h1-CRT-01"), 0);
    CHECK_EQ(std::strcmp(c2, "h2-CRT-01"), 0);
    CHECK(std::strcmp(c1, c2) != 0);
}

TEST(missing_hotel_id_cannot_create_a_cart_topic_or_identity)
{
    char topic[logic::MQTT_TOPIC_SIZE];
    char client[logic::MQTT_CLIENT_SIZE];

    CHECK(!logic::build_cart_topic(topic, sizeof topic, "", "CRT-01", "status"));
    CHECK(!logic::build_cart_topic(topic, sizeof topic, nullptr, "CRT-01", "status"));
    CHECK(!logic::build_mqtt_client_id(client, sizeof client, nullptr, "CRT-01"));
    CHECK(!logic::is_valid_cart_username("CRT-01", nullptr, "CRT-01"));
    CHECK(!logic::is_valid_cart_username("cart-CRT-01", "", "CRT-01"));
}

TEST(invalid_identifiers_or_short_buffers_are_rejected)
{
    char small_buf[16];
    char topic[logic::MQTT_TOPIC_SIZE];

    CHECK(!logic::build_cart_topic(small_buf, sizeof small_buf, "1", "CRT-01", "status"));
    CHECK(!logic::build_cart_topic(topic, sizeof topic, "abc", "CRT-01", "status"));
    CHECK(!logic::build_cart_topic(topic, sizeof topic, "1", "CRT/01", "status"));
    CHECK(!logic::build_cart_topic(topic, sizeof topic, "1", "CRT-01", ""));
    CHECK(!logic::build_cart_topic(topic, sizeof topic, "1", "CRT-01", "+"));
}

TEST(deterministic_per_cart_mqtt_usernames_are_hotel_and_cart_scoped)
{
    char u1[logic::MQTT_USER_SIZE];
    char u2[logic::MQTT_USER_SIZE];
    char small_buf[10];

    CHECK(logic::build_mqtt_username(u1, sizeof u1, "1", "CRT012026"));
    CHECK_EQ(std::strcmp(u1, "cart-h1-CRT012026"), 0);

    CHECK(logic::build_mqtt_username(u2, sizeof u2, "2", "CRT012026"));
    CHECK_EQ(std::strcmp(u2, "cart-h2-CRT012026"), 0);
    CHECK(std::strcmp(u1, u2) != 0);

    // Reject missing hotel_id, invalid ids, or short buffers
    CHECK(!logic::build_mqtt_username(u1, sizeof u1, "", "CRT-01"));
    CHECK(!logic::build_mqtt_username(u1, sizeof u1, nullptr, "CRT-01"));
    CHECK(!logic::build_mqtt_username(u1, sizeof u1, "0", "CRT-01"));
    CHECK(!logic::build_mqtt_username(u1, sizeof u1, "1", "CRT/01"));
    CHECK(!logic::build_mqtt_username(small_buf, sizeof small_buf, "1", "CRT-01"));
}

TEST(shared_or_mismatched_cart_usernames_are_rejected)
{
    CHECK(logic::is_valid_cart_username("cart-h7-CRT-01", "7", "CRT-01"));

    CHECK(!logic::is_valid_cart_username(nullptr, "7", "CRT-01"));
    CHECK(!logic::is_valid_cart_username("", "7", "CRT-01"));
    CHECK(!logic::is_valid_cart_username("shared", "7", "CRT-01"));
    CHECK(!logic::is_valid_cart_username("packcheck-backend", "7", "CRT-01"));
    CHECK(!logic::is_valid_cart_username("packcheck-ota", "7", "CRT-01"));
    CHECK(!logic::is_valid_cart_username("cart-h8-CRT-01", "7", "CRT-01"));
    CHECK(!logic::is_valid_cart_username("cart-h7-CRT-02", "7", "CRT-01"));
    CHECK(!logic::is_valid_cart_username("cart-h7-crt-01", "7", "CRT-01"));
    CHECK(!logic::is_valid_cart_username("h7-CRT-01", "7", "CRT-01"));
}

TEST(cart_password_rejects_empty_short_and_whitespace_only_values)
{
    CHECK(logic::is_valid_cart_password("a1b2c3d4e5f6"));
    CHECK(logic::is_valid_cart_password("correct-horse-battery"));

    CHECK(!logic::is_valid_cart_password(nullptr));
    CHECK(!logic::is_valid_cart_password(""));
    CHECK(!logic::is_valid_cart_password("short"));
    CHECK(!logic::is_valid_cart_password("12345678901"));
    CHECK(!logic::is_valid_cart_password("            "));
}
