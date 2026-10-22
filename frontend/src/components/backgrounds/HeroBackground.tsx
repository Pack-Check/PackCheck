"use client";

import React from "react";
import { useAppTheme } from "@/context/ThemeContext";

/**
 * HeroBackground Component
 * 
 * Handles the background rendering for the Hero section ("Luxury Hospitality Operations").
 * This section's design is locked and rendered with pixel-perfect visual fidelity.
 */
export default function HeroBackground() {
  const { isDark } = useAppTheme();

  return (
    <div
      className="absolute inset-0 pointer-events-none z-0 transition-all duration-500"
      style={{
        backgroundColor: isDark ? "var(--lux-bg)" : "#FAF8F5",
        backgroundImage: isDark
          ? "url('/images/black_theme.png')"
          : "url('/images/white_theme.png')",
        backgroundPosition: "right center",
        backgroundRepeat: "no-repeat",
        backgroundSize: "cover",
      }}
    >
      {/* Light theme ambient overlays */}
      {!isDark && (
        <>
          {/* Soft warm vignette — left side readability, right side lets cart show through */}
          <div
            className="absolute inset-0 pointer-events-none z-[1]"
            style={{
              background:
                "linear-gradient(to right, rgba(250,248,245,0.94) 0%, rgba(250,248,245,0.80) 30%, rgba(250,248,245,0.12) 56%, transparent 100%)",
            }}
          />
          {/* Subtle gold atmospheric glow — top-left warmth */}
          <div
            className="absolute top-0 left-0 w-[60%] h-[60%] pointer-events-none z-[1]"
            style={{
              background:
                "radial-gradient(ellipse at 20% 10%, rgba(216,168,74,0.07) 0%, transparent 60%)",
            }}
          />
          {/* Warm spotlight glow behind cart area */}
          <div
            className="absolute pointer-events-none z-[2]"
            style={{
              top: "5%",
              right: "0%",
              width: "58%",
              height: "90%",
              background:
                "radial-gradient(ellipse at 55% 45%, rgba(216,168,74,0.13) 0%, rgba(216,168,74,0.05) 35%, transparent 65%)",
            }}
          />
        </>
      )}
    </div>
  );
}
