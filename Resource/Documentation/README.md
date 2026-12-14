# Dark Sci-Fi Modular Blender Asset Pack

- Blender 5.2 authoring source, metric units, +Z up, -Y forward.
- Low-poly modular humanoid uses a 7-head heroic proportion and HUM_v1 shared skeleton.
- The pulse rifle is a multi-part runtime asset with receiver, barrel, muzzle, stock, grip, magazine, optic, rail, energy coils and status lighting.
- Rifle animation clips include equip-to-aim, breathing aim idle and firing recoil poses for upper-body layering after weapon pickup.
- Humanoid and void rigs include distinct fall and collapse death actions.
- Void quadruped is an original low-center, four-legged assault creature with VOID_v1 modular overlays.
- Ship controls, pilot seat, medical bed and power junction include rounded housings, articulated supports, hydraulics, conduits and emissive instruments.
- Ship walls and floor tiles use a 2 m module and 0.25 m snap grid.
- Materials use dark gunmetal, oxidized armor, cold cyan displays, warning amber, desaturated skin and violet-red alien tissue.
- Animation clips include walk, run, left/right turn, attack, jump, rifle aiming, death, turn interpolation poses, and walk/run transitions.
- Projectile meshes use a centered pivot and -Y forward axis; gameplay controls their translation.

## Libraries

The runtime shares mesh projections across instances with the same model and render pose. Noctis trees and both power states of city buildings are prewarmed at load time. Other meshes enter the cache on first use. Animated poses use a bounded per-mesh cache.

Intact power relay stacks start at the roof slab and use short vertical segments to reduce occlusion artifacts in the isometric runtime renderer.

Window geometry is part of each building mesh. Unpowered and collapsed variants use non-emissive dark glass.

In the game renderer, camera-facing building and tree triangles have negative signed area after isometric projection. The renderer keeps those faces and sorts them from far to near using camera depth.

- `DarkSciFi_ModularAssetPack.blend`: complete source and showcase scene.
- `Libraries/Humanoid_Modular.blend`: human rig, body parts, clothing, equipment, rifle and actions.
- `Libraries/Void_Quadruped.blend`: quadruped rig, modular parts, actions.
- `Libraries/Void_Queen.blend`: queen rig with walk, volley, burrow and emergence actions.
- `Libraries/Void_BroodPod.blend`: sealed airborne pod and opened ground pod. The finale exporter bakes both meshes and the queen's emergence poses into `SimpleGame/Data/FinaleMeshes.txt`.
- `Libraries/Ship_ModularKit.blend`: walls, controls, medical devices, floor tiles/materials.
- `Libraries/Space_Asteroids.blend`: four low-poly asteroids and drift-spin actions.
- `Libraries/Projectile_Meshes.blend`: ballistic, armor-piercing, plasma projectiles and spent casing.
- `Libraries/ShipInterior_Props.blend`: cargo, lockers, bunks, galley, workbench, life support, vents, pipe rack, emergency gear and shelving.
- `Libraries/NavigationDataProps.blend`: navigation core, data slates, holographic clipboard, memory canister and identity chip.
- `Libraries/AdditionalShipProps.blend`: communications, drone maintenance, fabrication, science, survival and security props.
- `Libraries/TutorialLevel1_Replacements.blend`: medical terminal, weapon-arm rig, auxiliary engine, magazine, pickup effect and story documents.
- `Libraries/SpaceTravel_Replacements.blend`: player ship, six campaign planets and six debris families.
- `Libraries/DestinationArrival_Replacements.blend`: docking gantry, infected structure, light pylons and docked player ship.
- `Libraries/RemainingWorld_Replacements.blend`: floor tiles, infection traces, markers, signals, status effects, backdrop debris and engine plumes.

See `AnimationAndAssembly.json` for clip mapping and blend recommendations.
