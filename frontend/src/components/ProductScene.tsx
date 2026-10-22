"use client";

import React, {
  useRef, useState, useEffect, useCallback, useMemo, Suspense,
} from "react";
import { RotateCcw, Pause, Play, X } from "lucide-react";
import { Canvas, useFrame } from "@react-three/fiber";
import { OrbitControls } from "@react-three/drei";
import { OrbitControls as OrbitControlsImpl } from "three-stdlib";
import PackCheckModel from "./PackCheckModel";
import StudioLighting from "./three/StudioLighting";
import StarField from "./three/StarField";
import { SCENE_BG, SCENE_GOLD } from "./three/sceneTokens";
import { useAppTheme } from "@/context/ThemeContext";
import * as THREE from "three";

/*
  ═══════════════════════════════════════════════════════════════════════
  MEASURED BOUNDING BOX — Check-newcart.glb (parsed from GLB JSON)
  ═══════════════════════════════════════════════════════════════════════
  native min: [ 7.281, -10.376, 118.300]
  native max: [88.662, 209.142, 257.950]
  native size: 81.38 × 219.52 × 139.65
  native center: [47.972, 99.383, 188.125]

  SCALE: 0.01093 → model height = 219.52 × 0.01093 ≈ 2.40 units
  SCALED center: [0.524, 1.086, 2.056]

  WORLD PLACEMENT STRATEGY:
    The model primitive is offset inside a turntable group so its
    scaled center lands exactly at [0, 1.086, 0] in world space.
    Offset = -(native_center × scale)  →  [-0.524, -1.086, -2.056]
    Turntable group sits at world origin [0, 0, 0].
    Camera targets [0, 1.086, 0] — the exact visual center of the cart.

  CAMERA MATH (FOV = 42°, half-FOV = 21°):
    - Scaled half-height from center: 2.40/2 = 1.20
    - Distance for 1.20 to fill 45% viewport: 1.20 / tan(21°) / 0.45 ≈ 6.2
    - Slight Z bias: use 5.2 — cart fills ~50% height, comfortable margins.

  CAMERA TARGET: [0, 1.086, 0]  (scaled bounding-box center, world space)
  CAMERA POSITION: [0, 1.086, 5.2]
  FOV: 42°
  ═══════════════════════════════════════════════════════════════════════
*/

// Model raw-space center × scale — used to offset model inside turntable group
const MODEL_SCALE = 0.01093;
const NATIVE_CENTER: [number, number, number] = [47.9715, 99.3831, 188.1246];
// Model-to-world offset: moves model so its visual center aligns with group origin
// After this offset the cart center is at world [0, 0, 0]
const MODEL_OFFSET: [number, number, number] = [
  -NATIVE_CENTER[0] * MODEL_SCALE,  // ≈ -0.524
  -NATIVE_CENTER[1] * MODEL_SCALE,  // ≈ -1.086
  -NATIVE_CENTER[2] * MODEL_SCALE,  // ≈ -2.056
];

// With the offset applied the cart center lands at world [0,0,0].
// Camera sits directly in front along +Z and targets [0,0,0].
const CAM_Z       = 4.8;
const CAM_FOV     = 42;
const DEFAULT_CAMERA_POS: [number, number, number] = [0, 0, CAM_Z];
const DEFAULT_TARGET:     [number, number, number] = [0, 0, 0];

/* ─────────────────────────────────────────────────────────────────────
   TURNTABLE CART — the model is offset inside a parent group so its
   visual center sits at the group's local origin [0,0,0].
   The parent group (turntable) rotates around its own Y axis — the cart
   spins in place like a product on a display stand.

   isAutoRotating controls the useFrame rotation.
   When false, the group stays still while OrbitControls handles manual drag.
 ───────────────────────────────────────────────────────────────────── */
function TurntableCart({
  isAutoRotating,
  isDark,
}: {
  isAutoRotating: boolean;
  isDark: boolean;
}) {
  const turntableRef = useRef<THREE.Group | null>(null);

  // Slow luxury-grade rotation: ~3.5°/s — one full rotation every ~100s
  useFrame((_, delta) => {
    if (!isAutoRotating) return;
    turntableRef.current.rotation.y += 0.0035 * delta * 60;
  });

  return (
    // Group at world origin. The model inside is offset so its native-space
    // center aligns with this group's local origin [0,0,0].
    // Rotating the group around Y spins the cart around its own vertical axis.
    <group ref={turntableRef} position={[0, 0, 0]}>
      <PackCheckModel
        scale={MODEL_SCALE}
        position={MODEL_OFFSET}
        goldColor={SCENE_GOLD[isDark ? "dark" : "light"]}
      />
    </group>
  );
}

/* ─────────────────────────────────────────────────────────────────────
   SCENE CONTENT — pure Three.js / R3F elements only. No HTML.
   Lighting rig lives in ./three/StudioLighting, the ambient star field in
   ./three/StarField — both driven by the shared tokens in ./three/sceneTokens.
   ───────────────────────────────────────────────────────────────────── */
function SceneContent({
  isInteractive,
  controlsRef,
  isAutoRotating,
  isDark,
  intensityScale = 1,
}: {
  isInteractive: boolean;
  controlsRef: React.RefObject<OrbitControlsImpl | null>;
  isAutoRotating: boolean;
  isDark: boolean;
  /** Fullscreen Quick Look runs hotter than the docked panel. */
  intensityScale?: number;
}) {
  return (
    <>
      {/* Hero product-shot rig: key + gold rim + kick + fill + env + contact shadow */}
      <StudioLighting isDark={isDark} intensityScale={intensityScale} />

      {/* Sparse depth-tiered star field — quiet atmosphere, never the hero */}
      <StarField isDark={isDark} />

      {/* Cart on its turntable — rotates around its own vertical Y axis */}
      <TurntableCart isAutoRotating={isAutoRotating} isDark={isDark} />

      {/* OrbitControls for manual drag/zoom — autoRotate OFF (we handle rotation ourselves) */}
      {isInteractive && (
        <OrbitControls
          ref={controlsRef}
          enableZoom={true}
          minDistance={2.0}
          maxDistance={16}
          enablePan={false}
          autoRotate={false}
          target={DEFAULT_TARGET}
          minPolarAngle={0.05}
          maxPolarAngle={Math.PI * 0.80}
        />
      )}
    </>
  );
}

/* ─────────────────────────────────────────────────────────────────────
   PRODUCT SCENE — exported component used by the Carts page & Workspace.
   SINGLE CANVAS ARCHITECTURE:
   A single, persistent WebGL Canvas is maintained across both normal (docked)
   and maximized (modal) views. Transitioning between normal and maximized
   changes the layout container dimensions and positioning while keeping the
   underlying WebGL rendering context continuously alive.
───────────────────────────────────────────────────────────────────── */
export default function ProductScene() {
  const { isDark } = useAppTheme();
  const [isExpanded, setIsExpanded]         = useState(false);
  const [isAutoRotating, setIsAutoRotating] = useState(true);
  const [modelError, setModelError]         = useState<string | null>(null);
  const controlsRef = useRef<OrbitControlsImpl | null>(null);

  useEffect(() => {
    if (!isExpanded) return;
    const prev = document.body.style.overflow;
    document.body.style.overflow = "hidden";
    const onKey = (e: KeyboardEvent) => {
      if (e.key === "Escape") setIsExpanded(false);
    };
    window.addEventListener("keydown", onKey);
    return () => {
      document.body.style.overflow = prev;
      window.removeEventListener("keydown", onKey);
    };
  }, [isExpanded]);

  /*
    RESET VIEW — explicitly restores camera to the framed position and
    snaps the OrbitControls target back to the cart's visual center.
    Does NOT touch the turntable rotation — cart keeps its current angle.
  */
  const handleReset = useCallback(() => {
    const controls = controlsRef.current;
    if (!controls) return;
    const cam = controls.object as THREE.PerspectiveCamera;
    cam.position.set(...DEFAULT_CAMERA_POS);
    controls.target.set(...DEFAULT_TARGET);
    controls.update();
  }, []);

  const glConfig = useMemo(() => ({
    alpha: false,          // solid background — no transparency bleed
    antialias: true,
    toneMapping: THREE.ACESFilmicToneMapping,
    toneMappingExposure: isExpanded ? 1.42 : 1.18,
    powerPreference: "high-performance" as const,
  }), [isExpanded]);

  const handleContextLost = useCallback((e: Event) => {
    e.preventDefault();
    setModelError("Graphics context lost. Please refresh the page.");
  }, []);

  const handleContextRestored = useCallback(() => {
    setModelError(null);
  }, []);

  /* Background color for the 3D scene — must EXACTLY match THEME_CONFIG.*.bg
     to avoid seams before useFrame lerp catches up on first render. */
  const sceneBg = isDark ? SCENE_BG.dark : SCENE_BG.light;

  return (
    <div className="w-full h-full relative group/scene">
      {/* Backdrop for Maximized View */}
      {isExpanded && (
        <div
          className="fixed inset-0 z-[9998] cursor-pointer transition-opacity duration-300"
          style={{ backgroundColor: "rgba(0,0,0,0.75)", backdropFilter: "blur(14px)", WebkitBackdropFilter: "blur(14px)" }}
          onClick={() => setIsExpanded(false)}
        />
      )}

      {/* ═══ SINGLE PERSISTENT CANVAS CONTAINER ══════════════════════════ */}
      <div
        className={
          isExpanded
            ? "fixed inset-0 z-[9999] flex items-center justify-center p-4 sm:p-6 md:p-8 pointer-events-none"
            : "w-full h-full relative overflow-hidden"
        }
      >
        <div
          className={
            isExpanded
              ? "pointer-events-auto relative z-20 w-[90vw] h-[86vh] max-w-[1600px] max-h-[920px] rounded-[20px] border flex flex-col overflow-hidden"
              : "w-full h-full relative"
          }
          style={
            isExpanded
              ? {
                  borderColor: "var(--lux-gold-border)",
                  backgroundColor: isDark ? "#080705" : "#e8e3db",
                  boxShadow: "0 32px 80px -16px rgba(0,0,0,0.95), 0 0 60px rgba(212,175,55,0.08)",
                }
              : undefined
          }
          onClick={isExpanded ? (e) => e.stopPropagation() : undefined}
          role={isExpanded ? "dialog" : undefined}
          aria-modal={isExpanded ? "true" : undefined}
          aria-label={isExpanded ? "3D Cart Inspector" : undefined}
        >
          {/* Modal Header — Shown only in Maximized view */}
          {isExpanded && (
            <div
              className="px-6 py-4 border-b flex items-center justify-between shrink-0"
              style={{ borderColor: "var(--lux-border)" }}
            >
              <div className="flex items-center gap-4">
                <div
                  className="w-1 h-8 rounded-full"
                  style={{ background: "linear-gradient(to bottom, var(--lux-gold), transparent)" }}
                />
                <div>
                  <div className="flex items-center gap-2">
                    <div className="w-1.5 h-1.5 rounded-full animate-pulse" style={{ backgroundColor: "var(--lux-gold)" }} />
                    <span className="text-[9px] uppercase tracking-[0.25em] font-semibold" style={{ color: "var(--lux-gold)" }}>
                      PackCheck Quick Look
                    </span>
                  </div>
                  <h3 className="text-sm font-light tracking-wide mt-0.5" style={{ color: "var(--lux-text-primary)" }}>
                    Smart Cart Series 01 · 3D Telemetry Inspector
                  </h3>
                </div>
              </div>

              <div className="flex items-center gap-2 sm:gap-3">
                <button
                  onClick={handleReset}
                  className="flex items-center gap-1.5 px-3.5 py-1.5 text-[10px] uppercase tracking-[0.18em] font-medium rounded-full border transition-all hover:scale-105 active:scale-95 cursor-pointer"
                  style={{ borderColor: "var(--lux-border)", color: "var(--lux-text-secondary)", backgroundColor: "var(--lux-bg-card)" }}
                >
                  <RotateCcw className="w-3 h-3" style={{ color: "var(--lux-gold)" }} strokeWidth={2} />
                  <span className="hidden sm:inline">Reset View</span>
                </button>

                <button
                  onClick={() => setIsAutoRotating((p) => !p)}
                  className="flex items-center gap-1.5 px-3.5 py-1.5 text-[10px] uppercase tracking-[0.18em] font-medium rounded-full border transition-all hover:scale-105 active:scale-95 cursor-pointer"
                  style={{
                    borderColor: isAutoRotating ? "var(--lux-gold-border)" : "var(--lux-border)",
                    color: isAutoRotating ? "var(--lux-gold)" : "var(--lux-text-secondary)",
                    backgroundColor: "var(--lux-bg-card)",
                  }}
                >
                  {isAutoRotating
                    ? <Pause className="w-3 h-3" style={{ color: "var(--lux-gold)" }} strokeWidth={2} />
                    : <Play className="w-3 h-3" style={{ color: "var(--lux-gold)" }} strokeWidth={2} />
                  }
                  <span className="hidden sm:inline">{isAutoRotating ? "Pause" : "Rotate"}</span>
                </button>

                <div className="w-px h-5 mx-1" style={{ backgroundColor: "var(--lux-border)" }} />

                <button
                  onClick={() => setIsExpanded(false)}
                  aria-label="Close"
                  className="w-9 h-9 rounded-full border flex items-center justify-center transition-all hover:scale-105 active:scale-95 cursor-pointer"
                  style={{ borderColor: "var(--lux-border)", color: "var(--lux-text-primary)", backgroundColor: "var(--lux-bg-card)" }}
                >
                  <X className="w-4 h-4" strokeWidth={2} />
                </button>
              </div>
            </div>
          )}

          {/* Canvas Wrapper */}
          <div className={isExpanded ? "flex-1 relative cursor-grab active:cursor-grabbing" : "w-full h-full relative"}>
            <Canvas
              dpr={isExpanded ? [1, 2] : [1, 1.5]}
              camera={{
                position: DEFAULT_CAMERA_POS,
                fov: CAM_FOV,
                near: 0.01,
                far: 200,
              }}
              gl={glConfig}
              scene={{ background: new THREE.Color(sceneBg) }}
              onCreated={({ gl, camera }) => {
                const domElement = gl.domElement;
                domElement.addEventListener("webglcontextlost", handleContextLost, false);
                domElement.addEventListener("webglcontextrestored", handleContextRestored, false);
                camera.lookAt(...DEFAULT_TARGET);
              }}
            >
              <Suspense fallback={null}>
                <SceneContent
                  isInteractive={isExpanded}
                  controlsRef={controlsRef}
                  isAutoRotating={isAutoRotating}
                  isDark={isDark}
                  intensityScale={isExpanded ? 1.15 : 1}
                />
              </Suspense>
            </Canvas>

            {/* ── Loading Overlay — HTML outside Canvas ── */}
            {!modelError && (
              <div
                className="absolute inset-0 z-10 flex items-center justify-center pointer-events-none transition-opacity duration-700"
                style={{ backgroundColor: isDark ? "rgba(8,7,5,0.93)" : "rgba(232,227,219,0.93)" }}
                ref={(el) => {
                  if (!el) return;
                  const t = setTimeout(() => {
                    el.style.opacity = "0";
                    setTimeout(() => { if (el) el.style.display = "none"; }, 700);
                  }, 2000);
                  return () => clearTimeout(t);
                }}
              >
                <div className="flex flex-col items-center gap-3">
                  <div
                    className="w-5 h-5 border-2 rounded-full animate-spin"
                    style={{ borderColor: "var(--lux-gold-border)", borderTopColor: "transparent" }}
                  />
                  <span className="text-[9px] uppercase tracking-[0.28em]" style={{ color: "var(--lux-text-faint)" }}>
                    Loading Model
                  </span>
                </div>
              </div>
            )}

            {/* ── Error Overlay — HTML outside Canvas ── */}
            {modelError && (
              <div
                className="absolute inset-0 z-20 flex items-center justify-center"
                style={{ backgroundColor: isDark ? "rgba(8,7,5,0.97)" : "rgba(232,227,219,0.97)" }}
              >
                <div className="text-center px-6">
                  <p className="text-sm font-medium mb-2" style={{ color: "var(--lux-red)" }}>
                    3D Model Unavailable
                  </p>
                  <p className="text-xs" style={{ color: "var(--lux-text-muted)" }}>{modelError}</p>
                </div>
              </div>
            )}

            {/* Navigation Hint — Shown in Maximized view */}
            {isExpanded && (
              <div
                className="absolute bottom-5 left-1/2 -translate-x-1/2 pointer-events-none px-5 py-2 rounded-full border backdrop-blur-md text-[9px] uppercase tracking-[0.25em] font-medium opacity-75 z-30"
                style={{ backgroundColor: "var(--lux-bg-card)", borderColor: "var(--lux-border)", color: "var(--lux-text-muted)" }}
              >
                Drag to rotate · Scroll to zoom · ESC to close
              </div>
            )}

            {/* Fullscreen Button — Shown in Docked view */}
            {!isExpanded && (
              <div className="absolute top-3 right-3 z-30">
                <div className="relative group/tooltip">
                  <button
                    onClick={() => setIsExpanded(true)}
                    aria-label="Inspect Cart"
                    className="flex items-center justify-center w-8 h-8 rounded-full border transition-all duration-300 backdrop-blur-md cursor-pointer hover:scale-105 active:scale-95 focus:outline-none"
                    style={{
                      backgroundColor: isDark ? "rgba(18,14,10,0.82)" : "rgba(255,255,255,0.88)",
                      borderColor: "var(--lux-border)",
                      color: "var(--lux-gold)",
                    }}
                  >
                    <svg
                      className="w-3.5 h-3.5"
                      viewBox="0 0 24 24"
                      fill="none"
                      stroke="currentColor"
                      strokeWidth="1.8"
                      strokeLinecap="round"
                      strokeLinejoin="round"
                    >
                      <path d="M8 3H5a2 2 0 0 0-2 2v3m18 0V5a2 2 0 0 0-2-2h-3m0 18h3a2 2 0 0 0 2-2v-3M3 16v3a2 2 0 0 0 2 2h3" />
                    </svg>
                  </button>
                  <div
                    className="absolute right-0 top-10 pointer-events-none opacity-0 group-hover/tooltip:opacity-100 transition-all duration-200 translate-y-1 group-hover/tooltip:translate-y-0 z-40 whitespace-nowrap px-2.5 py-1 text-[10px] uppercase tracking-[0.2em] font-medium rounded border"
                    style={{ backgroundColor: "var(--lux-bg-card)", borderColor: "var(--lux-gold-border)", color: "var(--lux-gold)" }}
                  >
                    Inspect Cart
                  </div>
                </div>
              </div>
            )}
          </div>

          {/* Modal Footer — Shown only in Maximized view */}
          {isExpanded && (
            <div
              className="px-6 py-3 border-t flex flex-wrap items-center justify-between gap-3 text-[10px] font-mono shrink-0"
              style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)", color: "var(--lux-text-faint)" }}
            >
              <div className="flex items-center gap-5">
                <span>Chassis: Anodized Aluminum</span>
                <span className="hidden sm:inline">|</span>
                <span className="hidden sm:inline">Sensors: ToF Dual Array</span>
                <span className="hidden md:inline">|</span>
                <span className="hidden md:inline">FOV: 360° Orbit</span>
              </div>
              <div className="flex items-center gap-2">
                <kbd
                  className="px-1.5 py-0.5 rounded border text-[9px] font-sans"
                  style={{ borderColor: "var(--lux-border)", color: "var(--lux-text-muted)" }}
                >
                  ESC
                </kbd>
                <span className="font-sans text-[9px] uppercase tracking-[0.15em]">to close</span>
              </div>
            </div>
          )}
        </div>
      </div>
    </div>
  );
}