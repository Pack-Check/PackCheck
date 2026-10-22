export interface RoomRequestItem {
  Floor: number;
  Request: string;
  MiniBar: "yes" | "no" | string;
}

export type FloorRoomsMap = Record<string, RoomRequestItem>;
export type HotelFloorsMap = Record<string, FloorRoomsMap>;

export const DEFAULT_ROYAL_RITIS_HOTEL_DATA: HotelFloorsMap = {
  "Floor 1": {
    "room101": {
      "Floor": 1,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room102": {
      "Floor": 1,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room103": {
      "Floor": 1,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room104": {
      "Floor": 1,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room105": {
      "Floor": 1,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room106": {
      "Floor": 1,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room107": {
      "Floor": 1,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room108": {
      "Floor": 1,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room109": {
      "Floor": 1,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room110": {
      "Floor": 1,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room111": {
      "Floor": 1,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room112": {
      "Floor": 1,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room113": {
      "Floor": 1,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room114": {
      "Floor": 1,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room115": {
      "Floor": 1,
      "Request": "Checkout Only",
      "MiniBar": "no"
    }
  },
  "Floor 2": {
    "room201": {
      "Floor": 2,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room202": {
      "Floor": 2,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room203": {
      "Floor": 2,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room204": {
      "Floor": 2,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room205": {
      "Floor": 2,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room206": {
      "Floor": 2,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room207": {
      "Floor": 2,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room208": {
      "Floor": 2,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room209": {
      "Floor": 2,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room210": {
      "Floor": 2,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room211": {
      "Floor": 2,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room212": {
      "Floor": 2,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room213": {
      "Floor": 2,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room214": {
      "Floor": 2,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room215": {
      "Floor": 2,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room216": {
      "Floor": 2,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room217": {
      "Floor": 2,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room218": {
      "Floor": 2,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room219": {
      "Floor": 2,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room220": {
      "Floor": 2,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room221": {
      "Floor": 2,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    }
  },
  "Floor 3": {
    "room301": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room302": {
      "Floor": 3,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room303": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room304": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room305": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room306": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room307": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room308": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room309": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room310": {
      "Floor": 3,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room311": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room312": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room313": {
      "Floor": 3,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room314": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room315": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room316": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room317": {
      "Floor": 3,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room318": {
      "Floor": 3,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room319": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room320": {
      "Floor": 3,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room321": {
      "Floor": 3,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    }
  },
  "Floor 4": {
    "room401": {
      "Floor": 4,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room402": {
      "Floor": 4,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room403": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room404": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room405": {
      "Floor": 4,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room406": {
      "Floor": 4,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room407": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room408": {
      "Floor": 4,
      "Request": "Checkout Only",
      "MiniBar": "yes"
    },
    "room409": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room410": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room411": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room412": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room413": {
      "Floor": 4,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room414": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room415": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room416": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room417": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room418": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    },
    "room419": {
      "Floor": 4,
      "Request": "Checkout Only",
      "MiniBar": "no"
    },
    "room420": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "yes"
    },
    "room421": {
      "Floor": 4,
      "Request": "Checkout & Cart Assistance",
      "MiniBar": "no"
    }
  }
};

import type { OperationalRequest } from "./mockDb";

export function parseRoyalRitisHotelRequests(
  hotelData: HotelFloorsMap,
  existingRequests: OperationalRequest[] = []
): OperationalRequest[] {
  const existingMap = new Map<string, OperationalRequest>();
  existingRequests.forEach(r => existingMap.set(r.id, r));

  const generatedRequests: OperationalRequest[] = [];

  Object.entries(hotelData).forEach(([floorKey, roomsMap]) => {
    if (!roomsMap || typeof roomsMap !== "object") return;
    const floorNum = parseInt(floorKey.replace(/\D/g, ""), 10) || 1;

    Object.entries(roomsMap).forEach(([roomKey, roomItem]) => {
      if (!roomItem || typeof roomItem !== "object") return;
      const roomNum = roomKey.replace(/^room/i, "");
      const reqId = `RR-${floorNum}-${roomNum}`;
      const existing = existingMap.get(reqId);

      const rawRequest = roomItem.Request;
      const isRequestEmpty = !rawRequest || rawRequest === "null" || rawRequest === "None";
      const title = isRequestEmpty ? "No Active Request" : rawRequest;
      const isCartAssistance = !isRequestEmpty && (title.toLowerCase().includes("cart") || title.toLowerCase().includes("assistance"));
      const miniBarStatus = isRequestEmpty ? "no" : String(roomItem.MiniBar || "no").toLowerCase();

      if (existing) {
        if (isRequestEmpty) {
          generatedRequests.push({
            ...existing,
            title,
            description: `${roomKey} (Floor ${floorNum}): ${title}. MiniBar: ${miniBarStatus}`,
            status: "Completed",
            reqFloor: floorNum,
            floor: floorNum,
            reqRoom: roomKey,
            requestType: title,
            miniBar: miniBarStatus,
          });
        } else {
          const hasChanged = existing.title !== title || existing.miniBar !== miniBarStatus || existing.status === "Completed";
          generatedRequests.push({
            ...existing,
            title,
            description: `${roomKey} (Floor ${floorNum}): ${title}. MiniBar: ${miniBarStatus}`,
            status: hasChanged ? "Pending" : existing.status,
            date: hasChanged ? new Date().toISOString().replace("T", " ").substring(0, 16) : existing.date,
            cartId: hasChanged ? "" : existing.cartId,
            reqFloor: floorNum,
            floor: floorNum,
            reqRoom: roomKey,
            requestType: title,
            miniBar: miniBarStatus,
          });
        }
      } else {
        generatedRequests.push({
          id: reqId,
          managerId: "RECEPTION",
          managerName: "Reception Desk",
          title,
          description: `${roomKey} (Floor ${floorNum}): ${title}. MiniBar: ${miniBarStatus}`,
          status: isRequestEmpty ? "Completed" : "Pending",
          date: new Date().toISOString().replace("T", " ").substring(0, 16),
          floor: floorNum,
          cartId: "",
          reason: title,
          actionState: isCartAssistance ? "Waiting" : "Sent",
          reqFloor: floorNum,
          reqRoom: roomKey,
          requestType: title,
          miniBar: miniBarStatus,
        });
      }
    });
  });

  // Preserve user custom additions that don't start with RR-
  existingRequests.forEach(r => {
    if (!r.id.startsWith("RR-") && !generatedRequests.some(g => g.id === r.id)) {
      generatedRequests.push(r);
    }
  });

  return generatedRequests.sort((a, b) => {
    if (a.status === "Pending" && b.status !== "Pending") return -1;
    if (a.status !== "Pending" && b.status === "Pending") return 1;
    const aIsCart = (a.title || "").includes("Cart Assistance");
    const bIsCart = (b.title || "").includes("Cart Assistance");
    if (aIsCart && !bIsCart) return -1;
    if (!aIsCart && bIsCart) return 1;
    return (a.reqFloor ?? 0) - (b.reqFloor ?? 0);
  });
}

