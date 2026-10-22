"use client";

import { useAppTheme } from "@/context/ThemeContext";

interface ThemeAwareBackgroundProps {
  darkSrc?: string;
  lightSrc?: string;
  darkFilter?: string;
  className?: string;
  style?: React.CSSProperties;
}

export default function ThemeAwareBackground({
  darkSrc = "/images/pp.png",
  lightSrc = "/images/gg.png",
  darkFilter = "brightness(1.8)",
  className = "",
  style = {},
}: ThemeAwareBackgroundProps) {
  const { isDark } = useAppTheme();

  const baseStyle: React.CSSProperties = {
    backgroundSize: "cover",
    backgroundPosition: "center",
    backgroundRepeat: "no-repeat",
    ...style,
  };

  return (
    <>
      <div
        className={`absolute inset-0 z-0 pointer-events-none transition-opacity duration-500 ease-in-out ${className}`}
        style={{
          ...baseStyle,
          backgroundImage: `url('${darkSrc}')`,
          filter: isDark ? darkFilter : "none",
          opacity: isDark ? 1 : 0,
        }}
        aria-hidden="true"
      />
      <div
        className={`absolute inset-0 z-0 pointer-events-none transition-opacity duration-500 ease-in-out ${className}`}
        style={{
          ...baseStyle,
          backgroundImage: `url('${lightSrc}')`,
          filter: "none",
          opacity: isDark ? 0 : 1,
        }}
        aria-hidden="true"
      />
    </>
  );
}
