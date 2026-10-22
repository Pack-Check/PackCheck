"use client";

import React, { createContext, useContext, useSyncExternalStore } from "react";
import { useTheme } from "next-themes";

interface ThemeContextType {
  theme: string;
  isDark: boolean;
  toggleTheme: () => void;
}

const ThemeContext = createContext<ThemeContextType | undefined>(undefined);

const emptySubscribe = () => () => {};

function useIsMounted() {
  return useSyncExternalStore(emptySubscribe, () => true, () => false);
}

export function ThemeContextProvider({
  children,
}: {
  children: React.ReactNode;
}) {
  const { resolvedTheme, setTheme } = useTheme();
  const mounted = useIsMounted();

  // Match ThemeProvider defaultTheme="light" on SSR / first paint to avoid hydration mismatch.
  // After mount, use the resolved theme from next-themes (incl. localStorage).
  const theme = mounted ? (resolvedTheme ?? "light") : "light";

  const isDark = theme === "dark";

  const toggleTheme = () => {
    setTheme(isDark ? "light" : "dark");
  };

  return (
    <ThemeContext.Provider
      value={{
        theme,
        isDark,
        toggleTheme,
      }}
    >
      {children}
    </ThemeContext.Provider>
  );
}

export function useAppTheme() {
  const context = useContext(ThemeContext);

  if (!context) {
    throw new Error(
      "useAppTheme must be used within ThemeContextProvider"
    );
  }

  return context;
}
