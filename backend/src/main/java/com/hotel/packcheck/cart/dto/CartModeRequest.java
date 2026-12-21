package com.hotel.packcheck.cart.dto;

import com.hotel.packcheck.cart.domain.CartMode;
import lombok.Getter;
import lombok.Setter;

@Getter
@Setter
public class CartModeRequest {

    private String cartId;
    private CartMode mode;
}