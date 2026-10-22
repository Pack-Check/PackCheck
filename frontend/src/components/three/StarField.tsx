"use client";

import { useMemo, useRef } from "react";
import { useFrame } from "@react-three/fiber";
import * as THREE from "three";
import { STAR_TIERS, type StarTier } from "./sceneTokens";

/*
  ═══════════════════════════════════════════════════════════════════════
  STAR FIELD — quiet atmospheric space around the cart
  ═══════════════════════════════════════════════════════════════════════
  Replaces the previous orbital ring of large, uniform, saturated gold
  spheres (which read as confetti bubbles).

  Design rules:
    · sparse — ~100 points total, mostly in the far tier
    · tiny + dim by default; only a rare few near points are brighter
    · size/opacity vary by simulated depth (tier radius bands) AND by
      real perspective falloff (sizeAttenuation), so it reads as volume
    · desaturated white / pale gold — saturated gold is reserved for the cart
    · additive blending with depthWrite off so points never punch holes
      through the model
  ═══════════════════════════════════════════════════════════════════════
*/

/** Soft round sprite so points are pinpricks, not square quads. */
function createStarTexture(): THREE.Texture {
  const size = 64;
  const canvas = document.createElement("canvas");
  canvas.width = size;
  canvas.height = size;
  const ctx = canvas.getContext("2d");

  if (ctx) {
    const half = size / 2;
    const gradient = ctx.createRadialGradient(half, half, 0, half, half, half);
    gradient.addColorStop(0, "rgba(255,255,255,1)");
    gradient.addColorStop(0.3, "rgba(255,255,255,0.55)");
    gradient.addColorStop(0.7, "rgba(255,255,255,0.12)");
    gradient.addColorStop(1, "rgba(255,255,255,0)");
    ctx.fillStyle = gradient;
    ctx.fillRect(0, 0, size, size);
  }

  const texture = new THREE.CanvasTexture(canvas);
  texture.needsUpdate = true;
  return texture;
}

/** Uniform distribution across a spherical shell (no visible ring/banding). */
function createTierPositions(tier: StarTier, seed: number): Float32Array {
  const positions = new Float32Array(tier.count * 3);
  // deterministic pseudo-random so the field doesn't reshuffle on re-render
  let s = seed;
  const rand = () => {
    s = (s * 16807) % 2147483647;
    return s / 2147483647;
  };

  for (let i = 0; i < tier.count; i++) {
    const u = rand() * 2 - 1;           // cos(polar)
    const theta = rand() * Math.PI * 2; // azimuth
    const planar = Math.sqrt(1 - u * u);
    // cube-root keeps density even through the shell's volume
    const radius =
      tier.minRadius +
      (tier.maxRadius - tier.minRadius) * Math.cbrt(rand());

    positions[i * 3] = Math.cos(theta) * planar * radius;
    positions[i * 3 + 1] = u * radius * 0.7; // slightly flattened dome
    positions[i * 3 + 2] = Math.sin(theta) * planar * radius;
  }

  return positions;
}

function StarTierPoints({
  tier,
  seed,
  isDark,
  texture,
}: {
  tier: StarTier;
  seed: number;
  isDark: boolean;
  texture: THREE.Texture;
}) {
  const groupRef = useRef<THREE.Group>(null);

  const geometry = useMemo(() => {
    const geo = new THREE.BufferGeometry();
    geo.setAttribute(
      "position",
      new THREE.BufferAttribute(createTierPositions(tier, seed), 3)
    );
    return geo;
  }, [tier, seed]);

  useFrame((_, delta) => {
    if (groupRef.current) {
      groupRef.current.rotation.y += delta * tier.driftSpeed;
    }
  });

  return (
    <group ref={groupRef}>
      <points geometry={geometry} frustumCulled={false}>
        <pointsMaterial
          map={texture}
          color={tier.color[isDark ? "dark" : "light"]}
          size={tier.size}
          sizeAttenuation
          transparent
          opacity={tier.opacity}
          depthWrite={false}
          blending={isDark ? THREE.AdditiveBlending : THREE.NormalBlending}
          toneMapped={false}
        />
      </points>
    </group>
  );
}

export default function StarField({ isDark }: { isDark: boolean }) {
  const texture = useMemo(() => createStarTexture(), []);

  return (
    <>
      {STAR_TIERS.map((tier, index) => (
        <StarTierPoints
          key={index}
          tier={tier}
          seed={1013 + index * 7919}
          isDark={isDark}
          texture={texture}
        />
      ))}
    </>
  );
}
