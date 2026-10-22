"use client";

import React, { useState, useRef, useEffect } from "react";
import { motion, AnimatePresence } from "framer-motion";
import { Delete, CornerDownLeft, X } from "lucide-react";

interface NumericKeypadInputProps {
  value: string;
  onChange: (value: string) => void;
  onEnter?: () => void;
  placeholder?: string;
  className?: string;
  maxLength?: number;
  id?: string;
}

export default function NumericKeypadInput({
  value,
  onChange,
  onEnter,
  placeholder = "",
  className,
  maxLength = 6,
  id = "room-number-input"
}: NumericKeypadInputProps) {
  const [isOpen, setIsOpen] = useState(false);
  const containerRef = useRef<HTMLDivElement>(null);
  const inputRef = useRef<HTMLInputElement>(null);

  useEffect(() => {
    function handleClickOutside(event: MouseEvent) {
      if (containerRef.current && !containerRef.current.contains(event.target as Node)) {
        setIsOpen(false);
      }
    }
    document.addEventListener("mousedown", handleClickOutside);
    return () => document.removeEventListener("mousedown", handleClickOutside);
  }, []);

  const handleKeyDown = (e: React.KeyboardEvent<HTMLInputElement>) => {
    if (e.key === "Escape") {
      setIsOpen(false);
    } else if (e.key === "Enter") {
      setIsOpen(false);
      if (onEnter) {
        onEnter();
      }
    }
  };

  const handleDigitClick = (digit: string) => {
    if (value.length < maxLength) {
      onChange(value + digit);
    }
    inputRef.current?.focus();
  };

  const handleBackspace = () => {
    onChange(value.slice(0, -1));
    inputRef.current?.focus();
  };

  const handleClear = () => {
    onChange("");
    inputRef.current?.focus();
  };

  const handleEnterClick = () => {
    setIsOpen(false);
    if (onEnter) {
      onEnter();
    } else if (inputRef.current?.form) {
      inputRef.current.form.requestSubmit();
    }
  };

  const handleInputChange = (e: React.ChangeEvent<HTMLInputElement>) => {
    const rawVal = e.target.value;
    const cleanVal = rawVal.replace(/\D/g, "").slice(0, maxLength);
    onChange(cleanVal);
  };

  return (
    <div ref={containerRef} className="relative w-full">
      <input
        ref={inputRef}
        id={id}
        type="text"
        inputMode="numeric"
        pattern="[0-9]*"
        value={value}
        onChange={handleInputChange}
        onFocus={() => setIsOpen(true)}
        onClick={() => setIsOpen(true)}
        onKeyDown={handleKeyDown}
        placeholder={placeholder}
        className={className}
        aria-expanded={isOpen}
        aria-haspopup="dialog"
        aria-label="Room number"
        autoComplete="off"
      />

      <AnimatePresence>
        {isOpen && (
          <motion.div
            initial={{ opacity: 0, y: 6, scale: 0.98 }}
            animate={{ opacity: 1, y: 0, scale: 1 }}
            exit={{ opacity: 0, y: 6, scale: 0.98 }}
            transition={{ duration: 0.18, ease: "easeOut" }}
            className="absolute left-0 right-0 top-full mt-2 z-50 p-3.5 rounded-xl border shadow-2xl backdrop-blur-md"
            style={{
              backgroundColor: "var(--lux-bg-card)",
              borderColor: "var(--lux-border)",
              boxShadow: "0 16px 36px -10px rgba(0, 0, 0, 0.4)"
            }}
            role="dialog"
            aria-label="Numeric Keypad"
          >
            {/* Header bar */}
            <div className="flex items-center justify-between pb-2.5 mb-3 border-b" style={{ borderColor: "var(--lux-border)" }}>
              <div className="flex items-center gap-2">
                <span className="text-[10px] uppercase tracking-[0.2em] font-medium" style={{ color: "var(--lux-text-muted)" }}>
                  Room Keypad
                </span>
              </div>
              <div className="flex items-center gap-2">
                <span className="text-xs font-mono font-bold tracking-wider px-2 py-0.5 rounded border" style={{ backgroundColor: "var(--lux-gold-bg)", borderColor: "var(--lux-gold-border)", color: "var(--lux-gold)" }}>
                  {value || "—"}
                </span>
                <button
                  type="button"
                  onClick={() => setIsOpen(false)}
                  className="p-1 rounded transition-colors hover:opacity-60"
                  style={{ color: "var(--lux-text-faint)" }}
                  aria-label="Close Keypad"
                >
                  <X className="h-3.5 w-3.5" strokeWidth={1.5} />
                </button>
              </div>
            </div>

            {/* Keypad Grid (1-9, CLR, 0, Backspace) */}
            <div className="grid grid-cols-3 gap-2 mb-2.5">
              {["1", "2", "3", "4", "5", "6", "7", "8", "9"].map((num) => (
                <button
                  key={num}
                  type="button"
                  onMouseDown={(e) => e.preventDefault()}
                  onClick={() => handleDigitClick(num)}
                  className="h-11 rounded-lg flex items-center justify-center text-sm font-mono font-medium transition-all hover:scale-[1.03] active:scale-[0.97]"
                  style={{
                    backgroundColor: "color-mix(in srgb, var(--lux-border) 40%, transparent)",
                    color: "var(--lux-text-primary)",
                    border: "1px solid var(--lux-border)"
                  }}
                  aria-label={`Digit ${num}`}
                >
                  {num}
                </button>
              ))}

              <button
                type="button"
                onMouseDown={(e) => e.preventDefault()}
                onClick={handleClear}
                className="h-11 rounded-lg flex items-center justify-center text-[10px] font-mono tracking-wider uppercase font-bold transition-all hover:scale-[1.03] active:scale-[0.97]"
                style={{
                  backgroundColor: "color-mix(in srgb, var(--lux-red, #ef4444) 15%, transparent)",
                  color: "var(--lux-red, #ef4444)",
                  border: "1px solid color-mix(in srgb, var(--lux-red, #ef4444) 30%, transparent)"
                }}
                aria-label="Clear room number"
              >
                CLR
              </button>

              <button
                type="button"
                onMouseDown={(e) => e.preventDefault()}
                onClick={() => handleDigitClick("0")}
                className="h-11 rounded-lg flex items-center justify-center text-sm font-mono font-medium transition-all hover:scale-[1.03] active:scale-[0.97]"
                style={{
                  backgroundColor: "color-mix(in srgb, var(--lux-border) 40%, transparent)",
                  color: "var(--lux-text-primary)",
                  border: "1px solid var(--lux-border)"
                }}
                aria-label="Digit 0"
              >
                0
              </button>

              <button
                type="button"
                onMouseDown={(e) => e.preventDefault()}
                onClick={handleBackspace}
                className="h-11 rounded-lg flex items-center justify-center text-sm font-medium transition-all hover:scale-[1.03] active:scale-[0.97]"
                style={{
                  backgroundColor: "color-mix(in srgb, var(--lux-amber, #f59e0b) 15%, transparent)",
                  color: "var(--lux-amber, #f59e0b)",
                  border: "1px solid color-mix(in srgb, var(--lux-amber, #f59e0b) 30%, transparent)"
                }}
                aria-label="Delete last digit"
              >
                <Delete className="h-4 w-4" strokeWidth={1.5} />
              </button>
            </div>

            {/* Enter / Submit Button Row */}
            <button
              type="button"
              onMouseDown={(e) => e.preventDefault()}
              onClick={handleEnterClick}
              className="w-full h-11 rounded-lg flex items-center justify-center gap-2 text-xs font-mono uppercase tracking-widest font-semibold transition-all hover:opacity-90 active:scale-[0.98]"
              style={{
                backgroundColor: "var(--lux-gold)",
                color: "var(--lux-bg)",
                border: "1px solid var(--lux-gold)"
              }}
              aria-label="Confirm Room Number and Enter"
            >
              <CornerDownLeft className="h-3.5 w-3.5" strokeWidth={2} />
              ENTER
            </button>
          </motion.div>
        )}
      </AnimatePresence>
    </div>
  );
}
