"use client";

import { useMemo, useRef } from "react";
import { useFrame } from "@react-three/fiber";
import { Environment, Lightformer } from "@react-three/drei";
import * as THREE from "three";
import { LIGHT_RIG, SCENE_BG, SCENE_GOLD_BRIGHT, type LightRig } from "./sceneTokens";

/*
  ═══════════════════════════════════════════════════════════════════════
  STUDIO LIGHTING — hero product-shot rig for the Smart Cart
  ═══════════════════════════════════════════════════════════════════════
  Key (front 3/4) + gold rim (back/top) + cool kick (opposite back) +
  low fill + local Lightformer environment + ground contact shadow.

  The rim light is the critical element: it traces a bright edge along the
  silhouette so the cart separates from the near-black backdrop.

  All intensities lerp on theme change so the dark ⇄ light transition stays
  smooth (behavior preserved from the previous implementation).

  `intensityScale` lets the fullscreen Quick Look run hotter than the
  docked panel — that view exists for close inspection.
  ═══════════════════════════════════════════════════════════════════════
*/

/** Cart is 2.40 units tall and centered at world origin → base sits at -1.20. */
const CART_BASE_Y = -1.2;

/* ─────────────────────────────────────────────────────────────────────
   GROUND POOL — soft radial contact patch beneath the cart.
   A hand-authored radial-gradient sprite rather than drei's ContactShadows:
   it is deterministic, costs no extra render target, and lets the dark
   theme *add* a warm light pool (a pure black shadow is invisible on a
   near-black backdrop) while the light theme *subtracts* a real shadow.
   ───────────────────────────────────────────────────────────────────── */
function createGroundTexture(): THREE.Texture {
  const size = 256;
  const canvas = document.createElement("canvas");
  canvas.width = size;
  canvas.height = size;
  const ctx = canvas.getContext("2d");

  if (ctx) {
    const half = size / 2;
    const gradient = ctx.createRadialGradient(half, half, 0, half, half, half);
    gradient.addColorStop(0, "rgba(255,255,255,1)");
    gradient.addColorStop(0.28, "rgba(255,255,255,0.62)");
    gradient.addColorStop(0.6, "rgba(255,255,255,0.18)");
    gradient.addColorStop(1, "rgba(255,255,255,0)");
    ctx.fillStyle = gradient;
    ctx.fillRect(0, 0, size, size);
  }

  const texture = new THREE.CanvasTexture(canvas);
  texture.needsUpdate = true;
  return texture;
}

function GroundPool({ ground }: { ground: LightRig["ground"] }) {
  const texture = useMemo(() => createGroundTexture(), []);

  return (
    <mesh
      rotation={[-Math.PI / 2, 0, 0]}
      position={[0, CART_BASE_Y + 0.004, 0]}
      renderOrder={-1}
    >
      <planeGeometry args={[ground.size, ground.size]} />
      <meshBasicMaterial
        map={texture}
        color={ground.color}
        transparent
        opacity={ground.opacity}
        depthWrite={false}
        toneMapped={false}
        blending={ground.additive ? THREE.AdditiveBlending : THREE.NormalBlending}
      />
    </mesh>
  );
}

type StudioLightingProps = {
  isDark: boolean;
  /** Multiplier applied to every light intensity. Docked = 1, fullscreen > 1. */
  intensityScale?: number;
};

export default function StudioLighting({
  isDark,
  intensityScale = 1,
}: StudioLightingProps) {
  const ambientRef = useRef<THREE.AmbientLight>(null);
  const keyRef = useRef<THREE.DirectionalLight>(null);
  const rimRef = useRef<THREE.DirectionalLight>(null);
  const kickRef = useRef<THREE.DirectionalLight>(null);
  const fillRef = useRef<THREE.DirectionalLight>(null);
  const haloRef = useRef<THREE.PointLight>(null);

  const bgTarget = useRef(new THREE.Color(SCENE_BG.dark));
  const colorTarget = useRef(new THREE.Color());

  useFrame((state, delta) => {
    const rig = isDark ? LIGHT_RIG.dark : LIGHT_RIG.light;
    const t = Math.min(1, delta * 5);

    if (state.scene.background instanceof THREE.Color) {
      bgTarget.current.set(isDark ? SCENE_BG.dark : SCENE_BG.light);
      state.scene.background.lerp(bgTarget.current, t);
    }

    if (ambientRef.current) {
      ambientRef.current.intensity = THREE.MathUtils.lerp(
        ambientRef.current.intensity,
        rig.ambientIntensity * intensityScale,
        t
      );
    }

    const lerpLight = (
      light: THREE.Light | null,
      color: string,
      intensity: number
    ) => {
      if (!light) return;
      colorTarget.current.set(color);
      light.color.lerp(colorTarget.current, t);
      light.intensity = THREE.MathUtils.lerp(
        light.intensity,
        intensity * intensityScale,
        t
      );
    };

    lerpLight(keyRef.current, rig.key.color, rig.key.intensity);
    lerpLight(rimRef.current, rig.rim.color, rig.rim.intensity);
    lerpLight(kickRef.current, rig.kick.color, rig.kick.intensity);
    lerpLight(fillRef.current, rig.fill.color, rig.fill.intensity);
    lerpLight(haloRef.current, rig.halo.color, rig.halo.intensity);
  });

  const rig = isDark ? LIGHT_RIG.dark : LIGHT_RIG.light;

  return (
    <>
      <ambientLight ref={ambientRef} intensity={rig.ambientIntensity} />

      {/* KEY — front 3/4, defines the form */}
      <directionalLight
        ref={keyRef}
        position={rig.key.position}
        intensity={rig.key.intensity}
        color={rig.key.color}
      />

      {/* RIM — behind + above: bright traced edge on the silhouette */}
      <directionalLight
        ref={rimRef}
        position={rig.rim.position}
        intensity={rig.rim.intensity}
        color={rig.rim.color}
      />

      {/* KICK — opposite back light so the far edge keeps definition */}
      <directionalLight
        ref={kickRef}
        position={rig.kick.position}
        intensity={rig.kick.intensity}
        color={rig.kick.color}
      />

      {/* FILL — low intensity, lifts shadow areas off pure black */}
      <directionalLight
        ref={fillRef}
        position={rig.fill.position}
        intensity={rig.fill.intensity}
        color={rig.fill.color}
      />

      {/* HALO — soft warm atmosphere behind the cart (never the brightest element) */}
      <pointLight
        ref={haloRef}
        position={[0, 1.2, -3.6]}
        intensity={rig.halo.intensity}
        color={rig.halo.color}
        distance={rig.halo.distance}
        decay={1.6}
      />

      {/* Local HDRI built from Lightformers — no CDN fetch. Drives the
          specular highlights that make the gold read as polished metal.
          `background` stays false so the page/canvas backdrop is untouched. */}
      <Environment
        key={isDark ? "env-dark" : "env-light"}
        resolution={128}
        frames={1}
        environmentIntensity={rig.envIntensity * intensityScale}
      >
        {/* large soft top box light — the primary reflection band */}
        <Lightformer
          form="rect"
          intensity={2.4}
          color="#fff6e6"
          position={[0, 5, 1]}
          rotation={[-Math.PI / 2, 0, 0]}
          scale={[10, 10, 1]}
        />
        {/* warm gold strip behind — reflected edge highlight */}
        <Lightformer
          form="rect"
          intensity={3.2}
          color={SCENE_GOLD_BRIGHT[isDark ? "dark" : "light"]}
          position={[0, 1.5, -5]}
          rotation={[0, 0, 0]}
          scale={[8, 3, 1]}
        />
        {/* cool side strips — give curved metal a readable falloff */}
        <Lightformer
          form="rect"
          intensity={1.4}
          color="#e6ecf6"
          position={[-5, 1, 2]}
          rotation={[0, Math.PI / 2, 0]}
          scale={[6, 4, 1]}
        />
        <Lightformer
          form="rect"
          intensity={1.1}
          color="#e6ecf6"
          position={[5, 1, 2]}
          rotation={[0, -Math.PI / 2, 0]}
          scale={[6, 4, 1]}
        />
      </Environment>

      {/* Ground contact pool — grounds the cart instead of floating in void */}
      <GroundPool key={isDark ? "ground-dark" : "ground-light"} ground={rig.ground} />
    </>
  );
}
