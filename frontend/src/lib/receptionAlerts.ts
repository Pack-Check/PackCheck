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

/**
 * Merges request lists from multiple alias sources into a single deduplicated list.
 * When two sources disagree on the same request ID, the version with higher urgency
 * (Pending > Completed > Cancelled, then newer date) wins.
 */
export function mergeAliasRequests(
  ...sources: Array<OperationalRequest[]>
): OperationalRequest[] {
  const byId = new Map<string, OperationalRequest>();

  const statusRank = (r: OperationalRequest): number => {
    if (r.status === "Pending") return 2;
    if (r.status === "Completed") return 1;
    return 0;
  };

  for (const source of sources) {
    for (const req of source) {
      const existing = byId.get(req.id);
      if (!existing) {
        byId.set(req.id, req);
      } else {
        const existingRank = statusRank(existing);
        const newRank = statusRank(req);
        if (
          newRank > existingRank ||
          (newRank === existingRank && req.date > existing.date)
        ) {
          byId.set(req.id, req);
        }
      }
    }
  }

  const merged = Array.from(byId.values());
  merged.sort((a, b) => {
    const ra = statusRank(a);
    const rb = statusRank(b);
    if (ra !== rb) return rb - ra;
    return (a.reqFloor ?? 0) - (b.reqFloor ?? 0);
  });
  return merged;
}

export interface AliasCoordinatorDeps {
  /** Number of alias keys being subscribed to (1 = primary only, 2 = primary + compact). */
  sourceCount: number;
  saveRequests: (requests: OperationalRequest[]) => void;
  setRequestsState: (requests: OperationalRequest[]) => void;
  clearingRooms?: ReadonlyMap<string, number>;
  onAlert: (req: OperationalRequest) => void;
  now?: () => number;
}

/**
 * Creates a coordinator that tracks snapshot data from multiple Firebase alias listeners.
 *
 * Rules:
 * - An empty/null snapshot updates only that alias's cache; it does NOT clear the combined
 *   request state while another alias still has usable data.
 * - The combined request state is cleared only when all configured aliases have delivered
 *   snapshots and the merged effective list is empty.
 * - The initial alert baseline is established only after all configured aliases have
 *   each delivered at least one usable (non-empty) snapshot. Empty snapshots do not count
 *   toward baseline readiness for an alias.
 * - After baseline, alert once per genuinely new, reopened, or meaningfully updated
 *   pending request, deduplicating across aliases.
 *
 * Returns a factory: call `createAliasHandler(aliasIndex)` to get the snapshot handler
 * for each individual alias listener (aliasIndex 0..sourceCount-1).
 */
export function createAliasCoordinator(deps: AliasCoordinatorDeps): {
  createAliasHandler: (aliasIndex: number) => (data: unknown) => void;
} {
  // Per-alias state
  const aliasData: Array<OperationalRequest[] | null> = Array(deps.sourceCount).fill(null);
  const aliasHasBaseline: boolean[] = Array(deps.sourceCount).fill(false);

  // Shared: combined prevRequests at last commit point for change-detection
  let prevCommittedRequests: OperationalRequest[] = [];
  let baselineEstablished = false;

  const getNow = () => (deps.now ? deps.now() : Date.now());

  /**
   * Recomputes combined state and decides whether to commit + alert.
   * Called after any alias delivers a snapshot.
   */
  function recompute() {
    // Determine which aliases have delivered a usable snapshot
    const baselineReady = aliasHasBaseline.every(Boolean);

    // Combined effective list from all aliases that have delivered usable data
    const usableSources = aliasData.filter(
      (d): d is OperationalRequest[] => d !== null
    );

    if (usableSources.length === 0) {
      // No alias has delivered usable data yet — clear to empty
      deps.saveRequests([]);
      deps.setRequestsState([]);
      prevCommittedRequests = [];
      return;
    }

    const merged = mergeAliasRequests(...usableSources);

    // We only write combined state once all configured aliases have delivered (or immediately
    // if we have more data than nothing). Write optimistically if we have any usable data,
    // but only clear to [] when all aliases have reported and merged is empty.
    // "all reported" means every aliasData slot is non-null (empty [] counts as reported).
    const allAliasesReported = aliasData.every((d) => d !== null);
    const allAliasesReportedEmpty = allAliasesReported && merged.length === 0;
    const hasAnyData = merged.length > 0;

    if (hasAnyData || allAliasesReportedEmpty) {
      deps.saveRequests(merged);
      deps.setRequestsState(merged);
    }

    if (!baselineEstablished) {
      if (baselineReady) {
        // All aliases have their first usable snapshot — establish baseline now
        baselineEstablished = true;
        prevCommittedRequests = merged;
      }
      // Not yet ready — don't alert
      return;
    }

    // Baseline is established; alert for changed requests
    const changed = findChangedPendingGuestRequests(
      merged,
      prevCommittedRequests,
      deps.clearingRooms,
      getNow()
    );

    prevCommittedRequests = merged;

    for (const req of changed) {
      deps.onAlert(req);
    }
  }

  return {
    createAliasHandler: (aliasIndex: number) => {
      return (data: unknown) => {
        const usable =
          data !== null &&
          data !== undefined &&
          typeof data === "object";

        if (!usable) {
          // Empty/null snapshot: mark this alias as having reported no data,
          // but do NOT clear aliasData[aliasIndex] if it previously had data —
          // set to empty list to indicate "this source is now empty"
          aliasData[aliasIndex] = [];
          // Do NOT set aliasHasBaseline for this alias — empty doesn't count
          recompute();
          return;
        }

        const hotelMap = data as HotelFloorsMap;
        const prev = prevCommittedRequests;
        const parsed = parseRoyalRitisHotelRequests(hotelMap, prev);

        if (parsed.length === 0) {
          aliasData[aliasIndex] = [];
          recompute();
          return;
        }

        // Usable non-empty snapshot for this alias
        aliasData[aliasIndex] = parsed;
        if (!aliasHasBaseline[aliasIndex]) {
          aliasHasBaseline[aliasIndex] = true;
        }

        recompute();
      };
    },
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

// Single-source handler: a direct implementation used by tests.
// It correctly seeds prevCommittedRequests from deps.getPrevRequests() so that
// existing Cancelled/Completed requests are preserved across calls.
export interface HotelRequestsSnapshotHandlerDeps {
  getPrevRequests: () => OperationalRequest[];
  saveRequests: (requests: OperationalRequest[]) => void;
  setRequestsState: (requests: OperationalRequest[]) => void;
  clearingRooms?: ReadonlyMap<string, number>;
  onAlert: (req: OperationalRequest) => void;
  now?: () => number;
}

export function createHotelRequestsSnapshotHandler(
  deps: HotelRequestsSnapshotHandlerDeps
): (data: unknown) => void {
  let hasLoadedInitial = false;
  // Seed prevCommittedRequests from deps so cancelled/completed state is preserved
  let prevCommittedRequests: OperationalRequest[] = deps.getPrevRequests();
  const getNow = () => (deps.now ? deps.now() : Date.now());

  return (data: unknown) => {
    const usable =
      data !== null && data !== undefined && typeof data === "object";

    if (!usable) {
      // Null/empty: clear state but do not mark initial load
      deps.saveRequests([]);
      deps.setRequestsState([]);
      prevCommittedRequests = [];
      return;
    }

    const hotelMap = data as HotelFloorsMap;
    const parsed = parseRoyalRitisHotelRequests(hotelMap, prevCommittedRequests);

    if (parsed.length === 0) {
      deps.saveRequests([]);
      deps.setRequestsState([]);
      // Do NOT mark hasLoadedInitial for empty parsed result
      prevCommittedRequests = [];
      return;
    }

    // Usable non-empty snapshot
    deps.saveRequests(parsed);
    deps.setRequestsState(parsed);

    if (!hasLoadedInitial) {
      hasLoadedInitial = true;
      prevCommittedRequests = parsed;
      // First usable snapshot — establish baseline, no alerts
      return;
    }

    // After baseline: alert for changed requests
    const changed = findChangedPendingGuestRequests(
      parsed,
      prevCommittedRequests,
      deps.clearingRooms,
      getNow()
    );
    prevCommittedRequests = parsed;

    for (const req of changed) {
      deps.onAlert(req);
    }
  };
}
