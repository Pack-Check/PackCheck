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
