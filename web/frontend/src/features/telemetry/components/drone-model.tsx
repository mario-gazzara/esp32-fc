"use client";

import { RoundedBox } from "@react-three/drei";
import { useFrame } from "@react-three/fiber";
import { useRef } from "react";
import type { Group } from "three";

import { channelMapOf, droneStore } from "@/lib/drone/drone-store";

import type { AttitudeSource } from "../lib/attitude";

// Un 5" a X, in unità di scena. Il muso guarda verso -Z, cioè lontano dalla
// telecamera: lo vediamo da dietro, come chi lo pilota.
const ARM = 0.62; // distanza dei motori dal centro, lungo x e lungo z

const CARBON = { color: "#1f1f23", roughness: 0.45, metalness: 0.35 };
const ANODIZED = { color: "#e11d48", roughness: 0.3, metalness: 0.7 };

// Eliche: ambra davanti (il colore del muso in tutta l'interfaccia), grigie
// dietro, per capire subito dov'è il muso. Il verso di rotazione è
// alternato, come sui motori veri (props out).
const MOTORS = [
  { x: -ARM, z: -ARM, front: true, spin: 1 },
  { x: ARM, z: -ARM, front: true, spin: -1 },
  { x: -ARM, z: ARM, front: false, spin: -1 },
  { x: ARM, z: ARM, front: false, spin: 1 },
];

// Gas della radio (CRSF 172-1811) → velocità delle eliche in rad/s.
const CRSF_MIN = 172;
const CRSF_MAX = 1811;
const MAX_PROP_SPEED = 40;

type Props = { attitude: AttitudeSource };

export function DroneModel({ attitude }: Props) {
  const body = useRef<Group>(null);
  const props = useRef<(Group | null)[]>([]);

  useFrame((_, delta) => {
    // Assi del drone (FRD): x avanti, y destra, z giù. Assi di three.js:
    // x destra, y su, z verso chi guarda (quindi indietro). Stessa rotazione,
    // assi rinominati: x_three = y, y_three = -z, z_three = -x.
    const { w, x, y, z } = attitude.quaternion;
    body.current?.quaternion.set(y, -z, -x, w);

    const speed = propSpeed();
    props.current.forEach((prop, i) => {
      if (prop) {
        prop.rotation.y += MOTORS[i].spin * speed * delta;
      }
    });
  });

  return (
    <group ref={body}>
      <Frame />
      <Stack />
      <Battery />
      <FpvCamera />
      <Antenna />

      {MOTORS.map((motor, i) => (
        <group key={i} position={[motor.x, 0, motor.z]}>
          <Motor />
          <group
            position={[0, 0.13, 0]}
            ref={(prop) => {
              props.current[i] = prop;
            }}
          >
            <Propeller color={motor.front ? "#ffa726" : "#8e99a8"} />
          </group>
        </group>
      ))}
    </group>
  );
}

function propSpeed(): number {
  const snapshot = droneStore.getSnapshot();
  const throttle = snapshot.rc?.channels[channelMapOf(snapshot).throttle] ?? 0;

  // 0 = la radio non ha mai mandato niente: eliche ferme.
  if (throttle < CRSF_MIN) {
    return 0;
  }

  const fraction =
    (Math.min(throttle, CRSF_MAX) - CRSF_MIN) / (CRSF_MAX - CRSF_MIN);
  return fraction * MAX_PROP_SPEED;
}

/** Piastra sotto, quattro bracci, piastra sopra e i distanziali tra le due. */
function Frame() {
  return (
    <group>
      <RoundedBox args={[0.34, 0.03, 0.66]} radius={0.012} castShadow>
        <meshStandardMaterial {...CARBON} />
      </RoundedBox>

      {MOTORS.map(({ x, z }, i) => (
        <RoundedBox
          key={i}
          args={[0.1, 0.035, Math.hypot(x, z)]}
          radius={0.014}
          position={[x / 2, 0, z / 2]}
          rotation={[0, Math.atan2(x, z), 0]}
          castShadow
        >
          <meshStandardMaterial {...CARBON} />
        </RoundedBox>
      ))}

      <RoundedBox
        args={[0.28, 0.02, 0.5]}
        radius={0.008}
        position={[0, 0.16, 0]}
        castShadow
      >
        <meshStandardMaterial {...CARBON} />
      </RoundedBox>

      {[
        [-0.11, -0.19],
        [0.11, -0.19],
        [-0.11, 0.19],
        [0.11, 0.19],
      ].map(([x, z], i) => (
        <mesh key={i} position={[x, 0.08, z]}>
          <cylinderGeometry args={[0.012, 0.012, 0.14, 12]} />
          <meshStandardMaterial {...ANODIZED} />
        </mesh>
      ))}
    </group>
  );
}

/** Flight controller ed ESC impilati tra le piastre, con il LED di stato. */
function Stack() {
  return (
    <group position={[0, 0.06, 0.02]}>
      <mesh>
        <boxGeometry args={[0.2, 0.025, 0.2]} />
        <meshStandardMaterial color="#14532d" roughness={0.6} />
      </mesh>
      <mesh position={[0, 0.045, 0]}>
        <boxGeometry args={[0.2, 0.02, 0.2]} />
        <meshStandardMaterial color="#1e3a8a" roughness={0.6} />
      </mesh>
      <mesh position={[0.07, 0.06, 0.07]}>
        <boxGeometry args={[0.02, 0.01, 0.02]} />
        <meshStandardMaterial
          color="#22c55e"
          emissive="#22c55e"
          emissiveIntensity={2}
        />
      </mesh>
    </group>
  );
}

/** La LiPo sopra la piastra, tenuta dallo strap. */
function Battery() {
  return (
    <group position={[0, 0.25, 0.03]}>
      <RoundedBox args={[0.2, 0.14, 0.4]} radius={0.025} castShadow>
        <meshStandardMaterial color="#27272a" roughness={0.7} />
      </RoundedBox>
      <mesh position={[0, 0.071, 0.05]}>
        <boxGeometry args={[0.16, 0.002, 0.18]} />
        <meshStandardMaterial color="#facc15" roughness={0.5} />
      </mesh>
      <mesh position={[0, 0, -0.08]}>
        <boxGeometry args={[0.21, 0.145, 0.04]} />
        <meshStandardMaterial color="#dc2626" roughness={0.8} />
      </mesh>
    </group>
  );
}

/** La telecamera FPV sul muso, inclinata verso l'alto come si vola. */
function FpvCamera() {
  return (
    <group position={[0, 0.09, -0.3]} rotation={[0.45, 0, 0]}>
      <RoundedBox args={[0.12, 0.12, 0.1]} radius={0.02} castShadow>
        <meshStandardMaterial color="#18181b" roughness={0.5} />
      </RoundedBox>
      <mesh position={[0, 0, -0.07]} rotation={[Math.PI / 2, 0, 0]}>
        <cylinderGeometry args={[0.04, 0.045, 0.05, 24]} />
        <meshStandardMaterial color="#09090b" metalness={0.6} roughness={0.3} />
      </mesh>
      <mesh position={[0, 0, -0.096]} rotation={[Math.PI / 2, 0, 0]}>
        <cylinderGeometry args={[0.028, 0.028, 0.004, 24]} />
        <meshStandardMaterial
          color="#1d4ed8"
          metalness={0.9}
          roughness={0.05}
        />
      </mesh>
    </group>
  );
}

/** L'antenna del video, dietro, piegata verso l'alto. */
function Antenna() {
  return (
    <group position={[0, 0.17, 0.3]} rotation={[-0.6, 0, 0]}>
      <mesh position={[0, 0.12, 0]}>
        <cylinderGeometry args={[0.008, 0.008, 0.24, 8]} />
        <meshStandardMaterial color="#3f3f46" />
      </mesh>
      <mesh position={[0, 0.25, 0]}>
        <sphereGeometry args={[0.025, 16, 16]} />
        <meshStandardMaterial color="#18181b" />
      </mesh>
    </group>
  );
}

/** Statore scuro sotto, campana metallica sopra, dado dell'elica. */
function Motor() {
  return (
    <group>
      <mesh position={[0, 0.03, 0]} castShadow>
        <cylinderGeometry args={[0.075, 0.075, 0.03, 32]} />
        <meshStandardMaterial color="#27272a" metalness={0.5} roughness={0.4} />
      </mesh>
      <mesh position={[0, 0.08, 0]} castShadow>
        <cylinderGeometry args={[0.07, 0.072, 0.07, 32]} />
        <meshStandardMaterial
          color="#d4d4d8"
          metalness={0.85}
          roughness={0.25}
        />
      </mesh>
      <mesh position={[0, 0.12, 0]}>
        <cylinderGeometry args={[0.02, 0.025, 0.03, 16]} />
        <meshStandardMaterial {...ANODIZED} />
      </mesh>
    </group>
  );
}

/** Elica a tre pale, leggermente inclinate come quelle vere. */
function Propeller({ color }: { color: string }) {
  return (
    <group>
      {[0, 1, 2].map((blade) => (
        <group key={blade} rotation={[0, (blade * 2 * Math.PI) / 3, 0]}>
          <mesh
            position={[0, 0, -0.17]}
            rotation={[0, 0, 0.25]}
            scale={[1, 1, 1]}
            castShadow
          >
            <boxGeometry args={[0.07, 0.008, 0.32]} />
            <meshStandardMaterial
              color={color}
              roughness={0.4}
              transparent
              opacity={0.92}
            />
          </mesh>
        </group>
      ))}
    </group>
  );
}
