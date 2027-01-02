package com.hotel.packcheck.cart.dto;

import com.hotel.packcheck.cart.domain.CartMode;
import lombok.AllArgsConstructor;
import lombok.Getter;

@Getter
@AllArgsConstructor
public class CartResponse {

    private Long cartRecordId;

    private String cartId;

    private CartMode mode;
}