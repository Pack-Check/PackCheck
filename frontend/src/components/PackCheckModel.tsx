import { useMemo } from "react";
import { useGLTF } from "@react-three/drei";
import type { ThreeElements } from "@react-three/fiber";
import * as THREE from "three";
import { GOLD_MATERIAL } from "./three/sceneTokens";

type PackCheckModelProps = {
  isReflected?: boolean;
  /** Base hue for gold surfaces — pass the --lux-gold token for the active theme. */
  goldColor?: string;
  /** Scales reflection contribution. Higher = stronger specular hot spots. */
  envMapIntensity?: number;
} & Omit<ThreeElements["primitive"], "object">;

function isGoldMaterial(color: THREE.Color): boolean {
  const hsl = { h: 0, s: 0, l: 0 };
  color.getHSL(hsl);
  return hsl.h >= 0.10 && hsl.h <= 0.15 && hsl.s >= 0.25 && hsl.l >= 0.30 && hsl.l <= 0.70;
}

export default function PackCheckModel({
  isReflected = false,
  goldColor,
  envMapIntensity = GOLD_MATERIAL.envMapIntensity,
  ...props
}: PackCheckModelProps) {
  const { scene } = useGLTF("/models/Check-newcart.glb");

  const modelScene = useMemo(() => {
    const cloned = isReflected ? scene.clone() : scene;
    cloned.traverse((child) => {
      const mesh = child as THREE.Mesh;
      if (!mesh.isMesh || !mesh.material) return;
      const mat = mesh.material as THREE.MeshStandardMaterial | THREE.MeshPhysicalMaterial;

      if (mat.color && isGoldMaterial(mat.color)) {
        /* POLISHED WARM GOLD — full metal, low roughness and a strong env
           contribution so highlights blow out into specular hot spots.
           Metal reads as metal only when it has bright reflections; the base
           hue stays anchored to the --lux-gold token. */
        if (goldColor) mat.color.set(goldColor);
        mat.metalness = GOLD_MATERIAL.metalness;
        mat.roughness = GOLD_MATERIAL.roughness;
        mat.envMapIntensity = envMapIntensity;
      } else if ("metalness" in mat && "roughness" in mat) {
        /* Non-gold structure (struts, tray, wheels) — satin, not mirror, but
           still picks up enough environment to stay legible in shadow. */
        const r = (mat as THREE.MeshStandardMaterial).roughness ?? 0.5;
        mat.roughness = THREE.MathUtils.clamp(Math.max(r, 0.42), 0.42, 0.85);
        if ((mat as THREE.MeshStandardMaterial).metalness < 0.1) {
          mat.metalness = 0.08;
        }
        mat.envMapIntensity = envMapIntensity * 0.55;
      }
      mat.needsUpdate = true;
    });
    return cloned;
  }, [scene, isReflected, goldColor, envMapIntensity]);

  return (
    <primitive
      object={modelScene}
      {...props}
    />
  );
}

useGLTF.preload("/models/Check-newcart.glb");
