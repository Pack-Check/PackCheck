package com.hotel.packcheck.telemetry.handler;

import com.hotel.packcheck.cart.domain.Cart;
import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.telemetry.firebase.FirebaseRealtimeService;
import com.hotel.packcheck.telemetry.state.CartState;
import com.hotel.packcheck.telemetry.state.CartStateStore;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.CsvSource;
import org.mockito.ArgumentCaptor;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;

import java.util.Map;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.atLeastOnce;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.verifyNoInteractions;

@ExtendWith(MockitoExtension.class)
class CartOnlineAndUpdateHandlerTest {

    @Mock
    private FirebaseRealtimeService firebase;

    private final Cart cart = CartStatusHandlerTest.cart(CartMode.ACTIVE);
    private final CartStateStore store = new CartStateStore();
    private CartOnlineHandler onlineHandler;
    private CartOtaStateHandler otaStateHandler;

    @BeforeEach
    void setUp() {
        onlineHandler = new CartOnlineHandler(store, firebase);
        otaStateHandler = new CartOtaStateHandler(store, firebase);
    }

    @ParameterizedTest
    @CsvSource({
            "DOWNLOADING, true",
            "REBOOTING,   true",
            "WAITING,     false",
            "FAILED,      false",
            "ALREADY,     false",
            "UPDATED,     false",
            "ROLLED_BACK, false"
    })
    void onlyDownloadingAndRebootingCountAsUpdating(String otaState, boolean updating) {
        otaStateHandler.handle(cart, new CartOtaStateMessage(otaState, "0.15.4"), false);

        assertEquals(updating, state().updating());
        assertEquals(updating, lastFirebaseWrite().get("updating"));
    }

    @Test
    void replayedUpdateStateIsIgnored() {
        otaStateHandler.handle(cart, new CartOtaStateMessage("DOWNLOADING", "0.15.4"), true);

        assertTrue(store.find("CRT-10").isEmpty());
        verifyNoInteractions(firebase);
    }

    @Test
    void cartStaysUpdatingThroughItsRestartUntilItConnects() {
        otaStateHandler.handle(cart, new CartOtaStateMessage("REBOOTING", "0.15.4"), false);

        onlineHandler.handle(cart, new CartOnlineMessage(false, "update"), false);
        assertEquals(false, state().online());
        assertTrue(state().updating());
        assertEquals(false, lastFirebaseWrite().get("online"));

        onlineHandler.handle(cart, new CartOnlineMessage(true, null), false);
        assertEquals(true, state().online());
        assertFalse(state().updating());
        assertEquals(false, lastFirebaseWrite().get("updating"));
    }

    @Test
    void replayedOnlineRestoresTheStateButDoesNotEndAnUpdate() {
        otaStateHandler.handle(cart, new CartOtaStateMessage("DOWNLOADING", "0.15.4"), false);

        onlineHandler.handle(cart, new CartOnlineMessage(true, null), true);

        assertEquals(true, state().online());
        assertTrue(state().updating());
        assertFalse(lastFirebaseWrite().containsKey("updating"));
    }

    @Test
    void onlineMessageWithoutAValueIsIgnored() {
        onlineHandler.handle(cart, new CartOnlineMessage(null, null), false);

        verifyNoInteractions(firebase);
    }

    private CartState state() {
        return store.find("CRT-10").orElseThrow();
    }

    @SuppressWarnings("unchecked")
    private Map<String, Object> lastFirebaseWrite() {
        ArgumentCaptor<Map<String, Object>> fields = ArgumentCaptor.forClass(Map.class);
        verify(firebase, atLeastOnce()).updateCartStatus(eq(7L), eq("CRT-10"), fields.capture());
        return fields.getValue();
    }
}
