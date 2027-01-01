export const AUTH_STORAGE_KEYS = [
  "pack_check_user",
  "pack_check_token",
  "pack_check_hotel_id",
  "pack_check_hotel_name",
] as const;

export type AuthStorageKey = (typeof AUTH_STORAGE_KEYS)[number];

function getBrowserStorage(kind: "local" | "session"): Storage | null {
  if (typeof window === "undefined") return null;
  try {
    return kind === "local" ? window.localStorage : window.sessionStorage;
  } catch {
    return null;
  }
}

export function getAuthStorage(rememberMe: boolean): Storage | null {
  return getBrowserStorage(rememberMe ? "local" : "session");
}

export function resolveActiveAuthStorage(): Storage | null {
  const session = getBrowserStorage("session");
  if (
    session &&
    (session.getItem("pack_check_user") !== null ||
      session.getItem("pack_check_token") !== null)
  ) {
    return session;
  }

  const local = getBrowserStorage("local");
  if (
    local &&
    (local.getItem("pack_check_user") !== null ||
      local.getItem("pack_check_token") !== null)
  ) {
    return local;
  }

  return session ?? local;
}

export function readAuthValue(key: AuthStorageKey): string | null {
  const session = getBrowserStorage("session");
  const local = getBrowserStorage("local");

  const active = resolveActiveAuthStorage();
  if (active) {
    const val = active.getItem(key);
    if (val !== null) return val;
  }

  const sessionVal = session?.getItem(key) ?? null;
  if (sessionVal !== null) return sessionVal;
  return local?.getItem(key) ?? null;
}

export function persistAuthCredentials(
  credentials: {
    token?: string | null;
    hotelId?: number;
    hotelName?: string | null;
  },
  rememberMe: boolean
): void {
  const target = getAuthStorage(rememberMe);
  const inactive = getAuthStorage(!rememberMe);

  if (inactive) {
    AUTH_STORAGE_KEYS.forEach((key) => inactive.removeItem(key));
  }
  if (!target) return;

  if (credentials.token) {
    target.setItem("pack_check_token", credentials.token);
  }
  if (credentials.hotelId !== undefined) {
    target.setItem("pack_check_hotel_id", String(credentials.hotelId));
  } else {
    target.removeItem("pack_check_hotel_id");
  }
  if (credentials.hotelName) {
    target.setItem("pack_check_hotel_name", credentials.hotelName);
  } else {
    target.removeItem("pack_check_hotel_name");
  }
}

export function syncAuthSessionStorage(
  sessionData: {
    userJson: string;
    hotelId?: number;
    hotelName?: string;
  },
  rememberMe: boolean
): void {
  const target = getAuthStorage(rememberMe);
  const inactive = getAuthStorage(!rememberMe);

  // If login() was called after a token was placed in the inactive storage,
  // carry over the token cleanly and purge all stale keys from inactive storage.
  let tokenToPreserve = target?.getItem("pack_check_token") ?? null;
  if (!tokenToPreserve && inactive) {
    tokenToPreserve = inactive.getItem("pack_check_token");
  }

  if (inactive) {
    AUTH_STORAGE_KEYS.forEach((key) => inactive.removeItem(key));
  }
  if (!target) return;

  target.setItem("pack_check_user", sessionData.userJson);
  if (tokenToPreserve) {
    target.setItem("pack_check_token", tokenToPreserve);
  }
  if (sessionData.hotelId !== undefined) {
    target.setItem("pack_check_hotel_id", String(sessionData.hotelId));
  } else {
    target.removeItem("pack_check_hotel_id");
  }
  if (sessionData.hotelName) {
    target.setItem("pack_check_hotel_name", sessionData.hotelName);
  } else {
    target.removeItem("pack_check_hotel_name");
  }
}

export function restoreStoredAuthSession(): {
  userJson: string | null;
  remembered: boolean;
  hotelIdRaw: string | null;
  hotelName: string | null;
} {
  const session = getBrowserStorage("session");
  const local = getBrowserStorage("local");

  const sessionUser = session?.getItem("pack_check_user") ?? null;
  if (sessionUser !== null) {
    return {
      userJson: sessionUser,
      remembered: false,
      hotelIdRaw: session?.getItem("pack_check_hotel_id") ?? null,
      hotelName: session?.getItem("pack_check_hotel_name") ?? null,
    };
  }

  const localUser = local?.getItem("pack_check_user") ?? null;
  if (localUser !== null) {
    return {
      userJson: localUser,
      remembered: true,
      hotelIdRaw: local?.getItem("pack_check_hotel_id") ?? null,
      hotelName: local?.getItem("pack_check_hotel_name") ?? null,
    };
  }

  return {
    userJson: null,
    remembered: false,
    hotelIdRaw: null,
    hotelName: null,
  };
}

export function getAuthToken(): string | null {
  return readAuthValue("pack_check_token");
}

export function getAuthHotelId(): string | null {
  return readAuthValue("pack_check_hotel_id");
}

export function getAuthHotelName(): string | null {
  return readAuthValue("pack_check_hotel_name");
}

export function setAuthHotelId(hotelId: number): void {
  const active = resolveActiveAuthStorage();
  active?.setItem("pack_check_hotel_id", String(hotelId));
}

export function clearAuthStorage(): void {
  const local = getBrowserStorage("local");
  const session = getBrowserStorage("session");
  AUTH_STORAGE_KEYS.forEach((key) => {
    local?.removeItem(key);
    session?.removeItem(key);
  });
}
