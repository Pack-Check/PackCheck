"use client";

import { Moon, Sun } from "lucide-react";
import { useAppTheme } from "@/context/ThemeContext";

interface ThemeToggleProps {
  className?: string;
}

export default function ThemeToggle({ className = "" }: ThemeToggleProps) {
  const { isDark, toggleTheme } = useAppTheme();

  return (
    <button
      onClick={toggleTheme}
      className={`theme-toggle ${className}`}
      aria-label={isDark ? "Switch to Light Luxury theme" : "Switch to Dark Luxury theme"}
      title={isDark ? "Light Luxury" : "Dark Luxury"}
    >
      {isDark ? (
        <Sun className="h-3.5 w-3.5" strokeWidth={1.5} />
      ) : (
        <Moon className="h-3.5 w-3.5" strokeWidth={1.5} />
      )}
    </button>
  );
}
