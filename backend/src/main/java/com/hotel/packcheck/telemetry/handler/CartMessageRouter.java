package com.hotel.packcheck.telemetry.handler;

import com.hotel.packcheck.cart.domain.Cart;
import com.hotel.packcheck.cart.service.CartService;
import com.hotel.packcheck.telemetry.mqtt.CartTopic;
import com.hotel.packcheck.telemetry.mqtt.MqttConnection;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.stereotype.Component;
import tools.jackson.core.JacksonException;
import tools.jackson.databind.ObjectMapper;

import java.util.Optional;

/**
 * Entry point for every message from a cart: finds the registered cart (and
 * with it the hotel) and passes the message to the handler for its channel.
 */
@Component
public class CartMessageRouter {

    private static final Logger log = LoggerFactory.getLogger(CartMessageRouter.class);

    private final CartService cartService;
    private final ObjectMapper objectMapper;
    private final CartStatusHandler statusHandler;
    private final CartOnlineHandler onlineHandler;
    private final CartOtaStateHandler otaStateHandler;

    public CartMessageRouter(
            MqttConnection mqttConnection,
            CartService cartService,
            ObjectMapper objectMapper,
            CartStatusHandler statusHandler,
            CartOnlineHandler onlineHandler,
            CartOtaStateHandler otaStateHandler) {

        this.cartService = cartService;
        this.objectMapper = objectMapper;
        this.statusHandler = statusHandler;
        this.onlineHandler = onlineHandler;
        this.otaStateHandler = otaStateHandler;

        mqttConnection.setMessageHandler(this::route);
    }

    void route(String topicName, String payload, boolean retained) {
        CartTopic topic;
        try {
            topic = CartTopic.parse(topicName);
        } catch (IllegalArgumentException exception) {
            log.warn("Ignored MQTT message: {}", exception.getMessage());
            return;
        }

        if (payload.isBlank()) {
            return; // an empty retained message only clears the stored one
        }

        Optional<Cart> cart = cartService.findCart(topic.cartId());
        if (cart.isEmpty()) {
            log.warn("Ignored {} message from unregistered cart {}.",
                    topic.channel(), topic.cartId());
            return;
        }

        try {
            dispatch(topic, cart.get(), payload, retained);
        } catch (JacksonException exception) {
            log.warn("Ignored {} message from cart {}: not valid JSON for this channel ({}).",
                    topic.channel(), topic.cartId(), exception.getOriginalMessage());
        }
    }

    private void dispatch(CartTopic topic, Cart cart, String payload, boolean retained) {
        switch (topic.channel()) {
            case STATUS -> statusHandler.handle(
                    cart,
                    objectMapper.readValue(payload, CartStatusMessage.class),
                    System.currentTimeMillis()
            );
            case ONLINE -> onlineHandler.handle(
                    cart,
                    objectMapper.readValue(payload, CartOnlineMessage.class),
                    retained
            );
            case OTA_STATE -> otaStateHandler.handle(
                    cart,
                    objectMapper.readValue(payload, CartOtaStateMessage.class),
                    retained
            );
            case TASK, MODE -> log.debug("Ignored the backend's own message on {}.", topic.name());
        }
    }
}
