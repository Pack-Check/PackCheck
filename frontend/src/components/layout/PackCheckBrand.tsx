"use client";

import Link from "next/link";
import { useAppTheme } from "@/context/ThemeContext";

export default function PackCheckBrand({ className = "" }: { className?: string }) {
  const { isDark } = useAppTheme();

  return (
    <Link
      href="/"
      className={`flex items-center group transition-opacity duration-300 hover:opacity-85 ${className}`}
      aria-label="PackCheck Home"
    >
      {/* ── PACKCHECK LOGO ── */}
      <img
        src="/images/logoo.png"
        alt="PackCheck"
        className="
          h-[48px]
          sm:h-[52px]
          md:h-[58px]
          lg:h-[62px]
          w-auto
          object-contain
          block
          flex-shrink-0
          transition-all
          duration-300
        "
        style={{
          backgroundImage: isDark
            ? "linear-gradient(100deg, #9B6D2F 0%, #C99A4A 20%, #F0D18A 42%, #DDB86D 58%, #B7833C 78%, #E0BD72 100%)"
            : "linear-gradient(100deg, #6B4215 0%, #8A581A 20%, #A96F20 40%, #7C4D12 58%, #5F3A0D 78%, #8F5C18 100%)",

          WebkitBackgroundClip: "text",
          WebkitTextFillColor: "transparent",

          filter: isDark
            ? "drop-shadow(0 0 5px rgba(212,175,55,0.18))"
            : "drop-shadow(0 1px 2px rgba(100,65,15,0.20))",
        }}
      />

      {/* ── TEXT LOCKUP ── */}
      <div
        className="
          ml-[10px]
          sm:ml-[16px]
          md:ml-[18px]
          lg:ml-[20px]
          flex
          flex-col
          justify-center
          flex-shrink-0
        "
      >
        {/* ── PACK-CHECK — METALLIC GOLD ── */}
        <span
          className="
            block
            text-[12px]
            sm:text-[15px]
            md:text-[20px]
            lg:text-[25px]
            font-light
            leading-none
            tracking-[0.16em]
            whitespace-nowrap
            bg-clip-text
            text-transparent
          "
          style={{
            backgroundImage: isDark
              ? "linear-gradient(100deg, #9B6D2F 0%, #C99A4A 20%, #F0D18A 42%, #DDB86D 58%, #B7833C 78%, #E0BD72 100%)"
              : "linear-gradient(100deg, #6B4215 0%, #8A581A 20%, #A96F20 40%, #7C4D12 58%, #5F3A0D 78%, #8F5C18 100%)",

            WebkitBackgroundClip: "text",
            WebkitTextFillColor: "transparent",

            filter: isDark
              ? "drop-shadow(0 0 5px rgba(212,175,55,0.18))"
              : "drop-shadow(0 1px 2px rgba(100,65,15,0.20))",
          }}
        >
          PACK-CHECK
        </span>

        {/* ── TAGLINE ── */}
        <span
          className="
            block
            mt-[5px]
            sm:mt-[7px]
            md:mt-[8px]
            lg:mt-[8px]
            text-[8px]
            sm:text-[9px]
            md:text-[10px]
            lg:text-[11px]
            font-medium
            leading-none
            tracking-[0.16em]
            whitespace-nowrap
          "
          style={{
            color: isDark
              ? "rgba(232,227,216,0.72)"
              : "#252525",
          }}
        >
          OPERATIONAL INTELLIGENCE. VERIFIED. REAL-TIME.
        </span>
      </div>
    </Link>
  );
}
