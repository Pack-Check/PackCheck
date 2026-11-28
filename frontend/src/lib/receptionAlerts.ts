import { parseRoyalRitisHotelRequests, type HotelFloorsMap } from "@/lib/hotelData";
import type { OperationalRequest } from "@/lib/mockDb";

/**
 * Returns true if the request represents an active, non-empty pending guest request
 * that should notify reception.
 */
export function isAlertablePendingRequest(req: OperationalRequest): boolean {
  if (req.status !== "Pending") return false;
  if (
    !req.title ||
    req.title === "No Active Request" ||
    req.requestType === "No Active Request" ||
    req.title.toLowerCase().includes("no active")
  ) {
    return false;
  }
  return true;
}

/**
 * Normalizes a floor/room key to match AuthContext's clearingRoomsRef mute map.
 */
export function getRoomMuteKey(
  req: Pick<OperationalRequest, "reqRoom" | "reqFloor" | "floor">
): string {
  const cleanRoom = (req.reqRoom || "").trim().toLowerCase().replace(/^room/i, "");
  return `floor${req.reqFloor ?? req.floor}-room${cleanRoom}`;
}

/**
 * Returns true only when `next` is a newly created, re-opened, or meaningfully
 * updated pending guest request compared to `prev`.
 */
export function hasRequestAlertChanged(
  next: OperationalRequest,
  prev: OperationalRequest | undefined
): boolean {
  if (!isAlertablePendingRequest(next)) return false;
  if (!prev) return true;
  if (prev.status !== "Pending") return true;

  const titleChanged = prev.title !== next.title && next.title !== "No Active Request";
  const miniBarTurnedOn = prev.miniBar !== next.miniBar && next.miniBar === "yes";
  return titleChanged || miniBarTurnedOn;
}

/**
 * Finds pending guest requests in `synced` that are genuinely new or updated
 * relative to `prevRequests`, excluding rooms temporarily muted after staff action.
 */
export function findChangedPendingGuestRequests(
  synced: OperationalRequest[],
  prevRequests: OperationalRequest[],
  clearingRooms?: ReadonlyMap<string, number>,
  now = Date.now()
): OperationalRequest[] {
  const prevMap = new Map(prevRequests.map((p) => [p.id, p]));

  return synced.filter((req) => {
    if (!isAlertablePendingRequest(req)) return false;

    if (clearingRooms) {
      const mutedUntil = clearingRooms.get(getRoomMuteKey(req));
      if (mutedUntil && now < mutedUntil) {
        return false;
      }
    }

    return hasRequestAlertChanged(req, prevMap.get(req.id));
  });
}

export interface HotelRequestsSnapshotHandlerDeps {
  getPrevRequests: () => OperationalRequest[];
  saveRequests: (requests: OperationalRequest[]) => void;
  setRequestsState: (requests: OperationalRequest[]) => void;
  clearingRooms?: ReadonlyMap<string, number>;
  onAlert: (req: OperationalRequest) => void;
  now?: () => number;
}

/**
 * Creates a Firebase RTDB snapshot processor for hotel room requests.
 *
 * - Empty/null or unusable snapshots clear local request state to `[]` without
 *   marking the initial baseline complete or dispatching alerts.
 * - The first usable populated snapshot establishes the startup baseline only
 *   and dispatches no alerts.
 * - Subsequent usable snapshots alert only for genuinely new, re-opened, or
 *   meaningfully updated pending guest requests.
 */
export function createHotelRequestsSnapshotHandler(
  deps: HotelRequestsSnapshotHandlerDeps
): (data: unknown) => void {
  let hasLoadedInitial = false;

  return (data: unknown) => {
    if (!data || typeof data !== "object") {
      deps.saveRequests([]);
      deps.setRequestsState([]);
      return;
    }

    const hotelMap = data as HotelFloorsMap;
    if (parseRoyalRitisHotelRequests(hotelMap, []).length === 0) {
      deps.saveRequests([]);
      deps.setRequestsState([]);
      return;
    }

    const prev = deps.getPrevRequests();
    const synced = parseRoyalRitisHotelRequests(hotelMap, prev);
    deps.saveRequests(synced);
    deps.setRequestsState(synced);

    if (!hasLoadedInitial) {
      hasLoadedInitial = true;
      return;
    }

    const changedRequests = findChangedPendingGuestRequests(
      synced,
      prev,
      deps.clearingRooms,
      deps.now ? deps.now() : Date.now()
    );

    for (const changedReq of changedRequests) {
      deps.onAlert(changedReq);
    }
  };
}

/**
 * Deduplicates incoming Firebase reception notification events against already-alerted
 * requests and invokes `onTrigger` at most once per genuinely new or updated request.
 */
export function processReceptionNotificationEvent(
  req: OperationalRequest | null | undefined,
  alertedRequests: Map<string, OperationalRequest>,
  onTrigger: (req: OperationalRequest) => void
): boolean {
  if (!req) return false;

  const prevAlerted = alertedRequests.get(req.id);
  if (!hasRequestAlertChanged(req, prevAlerted)) return false;

  alertedRequests.set(req.id, req);
  onTrigger(req);
  return true;
}

/**
 * Keeps the alerted-requests cache synchronized when requests leave Pending
 * or turn minibar off so future re-openings or minibar orders alert again.
 */
export function syncAlertedRequestsCache(
  requests: OperationalRequest[],
  alertedRequests: Map<string, OperationalRequest>
): void {
  if (alertedRequests.size === 0) return;

  const currentById = new Map(requests.map((r) => [r.id, r]));
  for (const [id, prevAlerted] of alertedRequests.entries()) {
    const current = currentById.get(id);
    if (!current || current.status !== "Pending") {
      alertedRequests.delete(id);
    } else if (prevAlerted.miniBar === "yes" && current.miniBar !== "yes") {
      alertedRequests.set(id, current);
    }
  }
}
