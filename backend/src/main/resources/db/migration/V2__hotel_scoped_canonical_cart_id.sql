DO $$
DECLARE
    duplicate_cart_ids TEXT;
BEGIN
    IF to_regclass('carts') IS NULL THEN
        RETURN;
    END IF;

    IF NOT EXISTS (
        SELECT 1
        FROM information_schema.columns
        WHERE table_schema = current_schema()
          AND table_name = 'carts'
          AND column_name = 'canonical_cart_id'
    ) THEN
        ALTER TABLE carts ADD COLUMN canonical_cart_id VARCHAR(255);
    END IF;

    UPDATE carts
    SET canonical_cart_id = UPPER(TRIM(cart_id))
    WHERE canonical_cart_id IS NULL
       OR canonical_cart_id <> UPPER(TRIM(cart_id));

    SELECT string_agg('hotel ' || hotel_id || ': ' || canonical_cart_id || ' (' || cart_count || ')', ', ')
    INTO duplicate_cart_ids
    FROM (
        SELECT hotel_id, UPPER(TRIM(cart_id)) AS canonical_cart_id, COUNT(*) AS cart_count
        FROM carts
        GROUP BY hotel_id, UPPER(TRIM(cart_id))
        HAVING COUNT(*) > 1
    ) duplicates;

    IF duplicate_cart_ids IS NOT NULL THEN
        RAISE EXCEPTION
            'Cannot enforce hotel-scoped canonical cart IDs; resolve duplicates within the same hotel first: %',
            duplicate_cart_ids;
    END IF;

    ALTER TABLE carts ALTER COLUMN canonical_cart_id SET NOT NULL;

    ALTER TABLE carts DROP CONSTRAINT IF EXISTS uk_canonical_cart_id;
    ALTER TABLE carts DROP CONSTRAINT IF EXISTS uk_cart_id;
    ALTER TABLE carts DROP CONSTRAINT IF EXISTS uk_cart_hotel;

    ALTER TABLE carts
        ADD CONSTRAINT uk_cart_hotel UNIQUE (hotel_id, canonical_cart_id);
END $$;
