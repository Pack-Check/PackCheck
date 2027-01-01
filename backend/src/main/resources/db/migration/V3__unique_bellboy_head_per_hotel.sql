DO $$
DECLARE
    duplicate_hotel_ids TEXT;
BEGIN
    IF to_regclass('bellboy_heads') IS NULL THEN
        RETURN;
    END IF;

    SELECT string_agg(
        'hotel_id=' || hotel_id || ' count=' || head_count,
        ', ' ORDER BY hotel_id
    )
    INTO duplicate_hotel_ids
    FROM (
        SELECT hotel_id, COUNT(*) AS head_count
        FROM bellboy_heads
        GROUP BY hotel_id
        HAVING COUNT(*) > 1
    ) duplicates;

    IF duplicate_hotel_ids IS NOT NULL THEN
        RAISE EXCEPTION
            'Cannot enforce one Bellboy Head per hotel; resolve existing duplicates first: %',
            duplicate_hotel_ids;
    END IF;

    ALTER TABLE bellboy_heads
        ADD CONSTRAINT uk_bellboy_head_hotel UNIQUE (hotel_id);
END $$;
