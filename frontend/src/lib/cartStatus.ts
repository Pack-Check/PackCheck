import type { Cart } from "@/lib/mockDb";

export interface RegisteredCartRecord {
  cartId: string;
  mode?: "ACTIVE" | "MAINTENANCE";
}

export function isRecord(value: unknown): value is Record<string, unknown> {
  return typeof value === "object" && value !== null;
}

/**
 * Parses a positive numeric hotel ID (matching backend Long IDs),
 * returning undefined for empty, zero, negative, non-integer, or wildcard values.
 */
export function parsePositiveHotelId(value: unknown): number | undefined {
  if (typeof value === "number") {
    return Number.isInteger(value) && value > 0 ? value : undefined;
  }
  if (typeof value === "string") {
    const trimmed = value.trim();
    if (!/^[1-9][0-9]*$/.test(trimmed)) return undefined;
    const parsed = Number(trimmed);
    return Number.isSafeInteger(parsed) && parsed > 0 ? parsed : undefined;
  }
  return undefined;
}

/**
 * Validates and trims a cart ID before embedding into a Firebase RTDB path segment.
 */
export function sanitizeRtdbCartId(cartId: string): string | null {
  const trimmed = (cartId || "").trim();
  if (!trimmed) return null;
  if (/[\.\#\$\[\]\/\s]/.test(trimmed)) return null;
  return trimmed;
}

/**
 * Returns the hotel-namespaced Firebase RTDB collection path `cartStatus/{hotelId}`.
 */
export function getCartStatusRootPath(hotelId: unknown): string | null {
  const parsed = parsePositiveHotelId(hotelId);
  return parsed ? `cartStatus/${parsed}` : null;
}

/**
 * Returns the hotel-namespaced Firebase RTDB cart status path `cartStatus/{hotelId}/{cartId}`.
 */
export function getCartStatusPath(hotelId: unknown, cartId: string): string | null {
  const rootPath = getCartStatusRootPath(hotelId);
  const safeCartId = sanitizeRtdbCartId(cartId);
  if (!rootPath || !safeCartId) return null;
  return `${rootPath}/${safeCartId}`;
}

/**
 * Legacy un-namespaced Firebase RTDB cart path (only used when legacy fallback is opted in).
 */
export function getLegacyCartStatusPath(cartId: string): string | null {
  const safeCartId = sanitizeRtdbCartId(cartId);
  return safeCartId ? `cartStatus/${safeCartId}` : null;
}

/**
 * Extracts live cart statuses from a hotel-scoped RTDB snapshot, filtering strictly to
 * registered carts for that hotel and rejecting any mismatched hotelId entries.
 */
export function extractHotelCartStatuses(
  snapshotData: unknown,
  registeredCarts: RegisteredCartRecord[],
  expectedHotelId?: number
): {
  liveStatusByCart: Map<string, Record<string, unknown>>;
  idleCartNorms: Set<string>;
} {
  const liveStatusByCart = new Map<string, Record<string, unknown>>();
  const idleCartNorms = new Set<string>();

  if (!isRecord(snapshotData) || registeredCarts.length === 0) {
    return { liveStatusByCart, idleCartNorms };
  }

  const normalizeCartId = (value?: string) => (value || "").trim().toUpperCase();
  const registeredIds = new Set(registeredCarts.map((cart) => normalizeCartId(cart.cartId)));

  Object.entries(snapshotData).forEach(([cartKey, rawVal]) => {
    if (!isRecord(rawVal)) return;
    if (expectedHotelId !== undefined && rawVal.hotelId !== undefined && rawVal.hotelId !== null) {
      if (parsePositiveHotelId(rawVal.hotelId) !== expectedHotelId) return;
    }

    const cartId = typeof rawVal.cartId === "string" && rawVal.cartId ? rawVal.cartId : cartKey;
    const norm = normalizeCartId(cartId);
    if (!registeredIds.has(norm)) return;

    const refusalReason =
      typeof rawVal.refused === "string" && rawVal.refused.trim()
        ? rawVal.refused.trim().toUpperCase()
        : undefined;

    liveStatusByCart.set(norm, rawVal);
    if (rawVal.taskStatus === "IDLE" && !refusalReason) {
      idleCartNorms.add(norm);
    }
  });

  return { liveStatusByCart, idleCartNorms };
}

export async function extractTaskErrorMessage(
  response: Pick<Response, "status" | "text">,
  fallback = "Could not send the request."
): Promise<string> {
  const rawBody = await response.text().catch(() => "");
  const trimmed = rawBody.trim();
  if (trimmed) {
    try {
      const parsed: unknown = JSON.parse(trimmed);
      if (isRecord(parsed)) {
        const msg = parsed.message ?? parsed.error;
        if (typeof msg === "string" && msg.trim()) {
          return msg.trim();
        }
      }
    } catch {
      // Plain text error body from TaskController
    }
    return trimmed;
  }
  if (response.status === 409) {
    return "Cart rejected the task request because it is busy or unavailable.";
  }
  return fallback;
}

/**
 * Replaces the cached cart list strictly with the backend-registered carts for
 * the active hotel, merging live RTDB telemetry when available and optionally
 * preserving same-hotel client state.
 */
export function reconcileSyncedCarts(
  registeredCarts: RegisteredCartRecord[],
  liveStatusByCart: Map<string, Record<string, unknown>>,
  existingCarts: Cart[],
  allowExistingFallback = true
): Cart[] {
  const normalizeCartId = (value?: string) => (value || "").trim().toUpperCase();

  return registeredCarts.map((apiCart) => {
    const norm = normalizeCartId(apiCart.cartId);
    const rawVal = liveStatusByCart.get(norm);
    const existing = allowExistingFallback
      ? existingCarts.find((cart) => normalizeCartId(cart.id) === norm)
      : undefined;

    if (rawVal) {
      const occStr = String(rawVal.occupancy ?? "").trim().toUpperCase();
      const taskStatus = typeof rawVal.taskStatus === "string" ? rawVal.taskStatus : "";
      const taskId = typeof rawVal.taskId === "string" && rawVal.taskId.trim()
        ? rawVal.taskId.trim()
        : undefined;
      const refused = typeof rawVal.refused === "string" && rawVal.refused.trim()
        ? rawVal.refused.trim().toUpperCase()
        : undefined;
      const reqFloor =
        typeof rawVal.requestedFloor === "number"
          ? rawVal.requestedFloor
          : (typeof rawVal.reqFloor === "number" ? rawVal.reqFloor : existing?.reqFloor);
      const reqRoom =
        typeof rawVal.requestedRoom === "string" && rawVal.requestedRoom
          ? rawVal.requestedRoom
          : (typeof rawVal.reqRoom === "string" && rawVal.reqRoom ? rawVal.reqRoom : existing?.reqRoom);

      return {
        id: apiCart.cartId,
        name: apiCart.cartId,
        floor: typeof rawVal.floor === "number" ? rawVal.floor : (existing?.floor ?? 1),
        status: apiCart.mode === "MAINTENANCE" ||
          String(rawVal.status ?? "").toLowerCase() === "maintenance"
          ? "Maintenance" as const
          : "Active" as const,
        occupancy: occStr === "EMPTY" || occStr === "AVAILABLE"
          ? "AVAILABLE" as const
          : "OCCUPIED" as const,
        currentTask: taskStatus === "IDLE"
          ? "Ready for dispatch"
          : (taskStatus || existing?.currentTask || "Ready for dispatch"),
        taskId,
        refused,
        battery: typeof rawVal.battery === "number" ? rawVal.battery : (existing?.battery ?? 100),
        motion: rawVal.motion ? String(rawVal.motion).trim().toUpperCase() : (existing?.motion ?? "STATIONARY"),
        reqFloor: taskStatus === "IDLE" ? undefined : reqFloor,
        reqRoom: taskStatus === "IDLE" ? undefined : reqRoom,
      };
    }

    return existing ?? {
      id: apiCart.cartId,
      name: apiCart.cartId,
      floor: 1,
      status: apiCart.mode === "MAINTENANCE" ? "Maintenance" as const : "Active" as const,
      occupancy: "AVAILABLE" as const,
      currentTask: "Ready for dispatch",
      battery: 100,
    };
  });
}

export function isBackendCartRecord(value: unknown): value is RegisteredCartRecord {
  return isRecord(value)
    && typeof value.cartId === "string"
    && value.cartId.trim().length > 0
    && (value.mode === undefined || value.mode === "ACTIVE" || value.mode === "MAINTENANCE");
}

/**
 * Parses the JSON body of GET /packcheck/carts.
 * Returns a validated list only when the payload is a JSON array and every
 * entry is valid (an empty array is valid and clears carts). Returns null for
 * non-array or malformed payloads.
 */
export function parseRegisteredCartsPayload(payload: unknown): RegisteredCartRecord[] | null {
  if (!Array.isArray(payload)) {
    return null;
  }

  const carts: RegisteredCartRecord[] = [];
  for (const cart of payload) {
    if (!isBackendCartRecord(cart)) {
      return null;
    }
    carts.push(cart);
  }
  return carts;
}

export interface CartSyncOutcome {
  ok: boolean;
  carts: RegisteredCartRecord[] | null;
  status?: number;
}

/**
 * Fetches GET /packcheck/carts and returns a validated outcome.
 * Network errors, non-2xx responses, invalid JSON, and non-array bodies all
 * return `{ ok: false, carts: null }` so callers preserve cached carts.
 */
export async function fetchRegisteredCarts(options: {
  url: string;
  token: string;
  signal?: AbortSignal;
  fetchImpl?: typeof fetch;
}): Promise<CartSyncOutcome> {
  const doFetch = options.fetchImpl ?? fetch;
  try {
    const res = await doFetch(options.url, {
      headers: { Authorization: `Bearer ${options.token}` },
      signal: options.signal,
    });
    if (!res.ok) {
      return { ok: false, carts: null, status: res.status };
    }
    const payload: unknown = await res.json();
    const parsed = parseRegisteredCartsPayload(payload);
    if (parsed === null) {
      return { ok: false, carts: null, status: res.status };
    }
    return { ok: true, carts: parsed, status: res.status };
  } catch {
    return { ok: false, carts: null };
  }
}

/**
 * Applies a CartSyncOutcome without overwriting cached/in-memory state or
 * marking the registry loaded when synchronization failed.
 */
export function applyCartSyncOutcome(
  outcome: CartSyncOutcome,
  callbacks: {
    onSuccess: (carts: RegisteredCartRecord[]) => void;
    onFailure: (status?: number) => void;
  }
): void {
  if (!outcome.ok || outcome.carts === null) {
    callbacks.onFailure(outcome.status);
    return;
  }
  callbacks.onSuccess(outcome.carts);
}
