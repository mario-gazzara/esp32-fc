"use client";

import { ContactShadows, Grid, OrbitControls } from "@react-three/drei";
import { Canvas } from "@react-three/fiber";

import type { AttitudeSource } from "../lib/attitude";
import { DroneModel } from "./drone-model";

type Props = { attitude: AttitudeSource };

/** La scena 3D: il drone sopra un pavimento a griglia, la telecamera dietro. */
export default function DroneScene({ attitude }: Props) {
  return (
    <Canvas shadows camera={{ position: [0, 1.4, 2.8], fov: 45 }}>
      <hemisphereLight args={["#e6ebf2", "#1b2330", 0.9]} />
      <directionalLight position={[3, 5, 2]} intensity={2} castShadow />
      <directionalLight position={[-3, 2, -2]} intensity={0.6} />

      <DroneModel attitude={attitude} />

      {/* Ombra morbida sul pavimento: aiuta a leggere l'inclinazione. */}
      <ContactShadows
        position={[0, -0.59, 0]}
        opacity={0.7}
        scale={4}
        blur={2.4}
        far={1.2}
      />

      <Grid
        position={[0, -0.6, 0]}
        args={[10, 10]}
        cellColor="#1f2732"
        sectionColor="#2f3b4c"
        fadeDistance={12}
        infiniteGrid
      />

      {/* Trascinando si gira intorno al drone; lo zoom è con la rotellina. */}
      <OrbitControls enablePan={false} minDistance={1.5} maxDistance={6} />
    </Canvas>
  );
}
