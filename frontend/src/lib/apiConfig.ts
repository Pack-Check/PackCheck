/**
 * Centralized API configuration for PackCheck backend services
 */
export const API_BASE_URL = (
  process.env.NEXT_PUBLIC_API_BASE_URL || "http://13.60.10.2"
).replace(/\/+$/, "");
