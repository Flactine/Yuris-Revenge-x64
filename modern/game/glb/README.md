# GLB unit import for the x64 engine

The regular `yr_game_x64` build includes GLB support by default. The game
supplies a bounded buffer through CCFileClass using its normal loose file
and MIX lookup. The parser has no filesystem callbacks. Embed textures in the
GLB so that the game's image decoder can read them from the same buffer.

## Building on Windows

Run in a VS 2026 x64 developer shell at the engine root with the normal game
prerequisites. Set the path to your existing FFmpeg SDK
as in the regular game build when native media playback is required.

```powershell
cmake -S . -B build/glb -G "Visual Studio 18 2026" -A x64 -T v145 -DBUILD_TESTING=ON -DTIBSUN_CODE_DIR="$PWD/reference/tibsun/code"
cmake --build build/glb --config Release --parallel 3 --target yr_game_x64 yr_glb_check yr_game_rgb888_check yr_game_hdr_bloom_check yr_game_voxel_check yr_dx11_voxel_projection_check
ctest --test-dir build/glb -C Release -R "^(yr_glb_(import|hardware|warp)|yr_game_(rgb888|hdr_bloom|voxel)_(hardware|warp)|voxel_projection_(hardware|warp))$" --output-on-failure
```

An explicit `-DYR_ENABLE_GLB=OFF` produces a VXL-only build and keeps the
protocol UI's PNG decoder. The default build needs no Diligent checkout,
network access for GLB, extra DLL, or changes to the original art. Existing
`YR_DILIGENT_DIR` values may still supply the parser headers from a matching
checkout. Clear that cache value to use the bundled versions.

The headers in `third_party` come from the DiligentTools tree at
`2bf8d521cf6972c0be8779089c0923bef5fb8bd8` (ThirdParty/tinygltf/tiny_gltf.h)
and its nlohmann/json submodule at `55f93686c01528224f448c19128836e7df245f72`
(single_include/nlohmann/json.hpp). Both MIT notices are included alongside
the headers and in the enabled game executable as RCDATA resources.
The bundled header comments omit personal contact email addresses but
retain author names, copyright notices and license terms.

## Import contract

See [the art tags](../../MOD-MIGRATION.md) and [the Grizzly sample](grizzly.ini).
The sample model is user content and isn't included in the source tree.
Only selected rigid mesh nodes are imported. Ancestors contribute transforms.
Blender glTF world axes +Z, +X and +Y map to vehicle forward, side and up.
Origin is subtracted before scaling. Place the common pivot in the DCC tool.
The art turret offset and weapon fire coordinates remain independent.

A successful import retains indexed triangles and vertex normals. It never
constructs a VXL stream, a voxel library, or synthetic HVA files. The body,
turret and optional barrel are transformed with the game locomotor, turret
pivot, relative heading and barrel elevation. A real single-layer external
HVA is optional. Translation is scaled by 1/12 and a missing clip defaults
to identity.

## Embedded actions

Select embedded rigid clips by name or zero-based #index. All keys are
optional. Each part independently selects the first applicable track.

1. Model3D.Animation.Fire plays once on vehicles, aircraft and building
   mounts. Elapsed ticks come from the actor's existing LastFireBulletFrame.
   A later shot retriggers the clip. The animated turret or barrel replaces
   that part's native recoil for the duration of the shot. Non-animated parts
   retain ordinary motion. Weapons that never set the timestamp cannot trigger it.
2. Model3D.Animation.Move loops on a moving vehicle or aircraft, using the
   existing locomotor movement flag. A hull can keep moving while its turret fires.
3. A part with a configured HVA uses that motion as its base.
4. Model3D.Animation loops on the simulation clock. Otherwise use the bind pose.

Loop phase follows the world clock. Stopping or leaving a fire clip resumes
the current phase. Detached debris and projectiles receive no actor actions.
The effects do not change weapon timing, aiming or muzzle coordinates.

STEP and LINEAR support translation, scale and quaternion rotation on the
mesh node or its ancestors. Each configured clip allows up to 1024 channels
and 4096 ticks. A shared import budget across all three clips limits the
total to 262144 keys and 262144 ancestor samples at depth up to 64.
Validation reads each key once per selected clip to check order and range.
Only the selected nodes and their parents are baked. The pose arrays use
48 bytes per sampled part per tick. Drawing tests movement only for art
that uses it and indexes a matrix in constant time without scanning actors,
allocating instance state or queuing events. Existing type reload clears all
clip data. A negative or future shot timestamp selects no fire animation.
Unsupported clips, including morph weights or cubic splines, fall back to
native assets. Skins and required extensions remain unsupported.

The current Grizzly example uses Body and Turret with separate owner
materials. Use Model3D.TeamColorMaterials=#1,#3 for the zero-based list,
or the original singular key for an exact name (commas included). The
keys are mutually exclusive. Resolve and validate the mask at import.
Run yr_glb_check hardware path/to/gtnk.glb pbr for this edition. Omit
the final argument for the original GZ model.

## Aircraft, structures, projectiles and debris

See [roles.ini](roles.ini) for illustrative art sections. The offline
gate applies to every role. Aircraft and visible voxel projectiles
use one Body node. A structure retains its SHP base and reads Turret
and optional Barrel from the building art section. A barrel-only
mount uses Barrel with the normal SHP draw order and three pivot offsets.
Its dimensions come from Model3D.Scale alone. Native VXL barrel scaling
still controls the native muzzle calculation. Supply only team materials
present on selected meshes. The two meshes
share the same model origin and depth test. Frozen fog records own
a flattened indexed copy, never a live mesh or a graphics handle.

Aircraft follow the locomotor and use the ground or bridge receiver.
Existing Techno visibility, tint and brightness hooks run before
compositing. Projectile facing comes from the projectile, debris
rotation from the bounce matrix. Projectiles and debris use HVA frame zero.
Standalone debris selects Body. ShareSource with ShareBodyData,
ShareTurretData or ShareBarrelData borrows the corresponding base mesh
and materials without copying geometry. A render registry tracks source
lifetimes with one link per type. Reloading art refreshes the lookup and
source destruction invalidates it without a scan. On save restore the first
draw rebuilds the association from rules after type loading. Use base rules
for these keys since map-only overrides may be unavailable on restore.
A fallback needs the corresponding native graphics. The meshes are
visual assets and do not supply physics, targeting or new weapons.

## Vehicle variants

Use one GLB per art section. Model3D.Turret.0 and Model3D.Barrel.0
override the unnumbered base names. For numbered mounts, bind every
remaining turret slot 1..TurretCount-1 explicitly. A dash hides the
turret for a slot above zero. An omitted numbered barrel is absent.
Gatling tanks use WeaponStages instead. A missing stage entry inherits
the corresponding base part. A dash suppresses the inherited barrel.
NoSpawnAlt requires Model3D.NoSpawnAlt to name an alternate body in the
same file. Model3D.NoSpawnAlt.HVA can supply its own rigid motion.
Additional turret and barrel meshes are rigid and follow the turret pose
and barrel pitch. Use a consistent spelling when reusing a node.

Resolve mount numbers using the native gunner/passenger selection and
the mount draw extension. A negative or out-of-range mount draws only
the hull. Gatling units read CurrentGattlingStage directly, including
decay. A different display type uses its own default art. Only a real
spawn manager with zero docked spawns selects the alternate body.
These decisions are visual only and are not persisted. Network games
continue to use VXL.

Each unique extra node shares the file-wide geometry and texture limits.
Missing nodes reject the entire import. The same three bounded pose
caches and final picture cache serve every combination. Both the CPU
and GPU keys include the immutable mesh identity alongside its pose.
A turret change reuses the hull, even when several vehicles choose
different turrets on the same frame. Releasing a type also retires the
extra GPU meshes. No global unit lookup or per-frame node search.
The spawn check uses the existing per-carrier dock count.

## Headlight projection

Model3D.Headlights=0.983,0.766,5.4 sets forward glTF Z, half spacing
around the X pivot (zero for one lamp) and reach in unscaled units.
All three are converted once on import. Omission or invalid geometry
disables projection. Emissive textures remain independent of this opt-in.
DynamicLighting and Daylight must be on. Fade between 17:00 and 19:00
and between 05:00 and 07:00 using game time. Use the hull pose before
turret rotation. Skip hidden, cloaked, disabled and airborne sources.

Only the DX11 tactical pass receives these cones. Each eligible draw adds
at most two bounded commands to the frame-local light pool, leaving at
least 48 slots for combat effects. No world scan, GPU readback, persistent
light history, extra textures or save fields. Cones skip the voxel incident
index. The shader uses the isometric ground metric, scene visibility and
relative depth to reject tall surfaces. This does not trace occlusion
behind obstacles. Existing point and segment lights retain their falloff.

## Materials and light

The importer accepts opaque glTF metallic-roughness materials. Embed PNG
or JPEG in GLB buffer views, with untransformed TEXCOORD_0 (float or
normalized unsigned byte/short). Base color pixels are converted from sRGB
to linear RGB before multiplying by baseColorFactor. The green and blue
channels of metallicRoughnessTexture are linear roughness and metallic
multipliers. All four texture slots use nearest sampling with repeat, mirrored
repeat or clamp. Model3D.Palette.N overrides the base color only. Only the
designated materials can produce player indices 16 to 31.

On import, Windows Imaging Component decodes each selected texture binding
in memory. No URI fetching is allowed. The dimension limit is 4096 per axis,
with 8,388,608 decoded pixels across selected bindings, counting repeated uses.
One pass per binding records both sRGB and an 8-bit fallback index for
base colors, or a pair of 4-bit surface values for material textures. The
CPU keeps four additional bytes per base texel (at most 32 MiB per model). A lazy 32-cubed color lookup bounds nearest-palette
searches. At most 256 x 32 shade entries are built once per model to keep
palette searches out of draws. The immutable GPU buffer stores one 32-bit
word per texel and ten descriptor words per batch, plus five descriptor
words for a normal map or ten for an emitter with optional normals.

For normalTexture, use a linear tangent-space image (+Y) and UV set 0.
The loader scales X and Y by normalTexture.scale, normalizes once and
packs the result into a 32-bit word. Zero scale bypasses this texture.
Export float VEC4 TANGENT for the closest match to the bake. The loader
transforms the tangent as a direction, adjusts its sign for mirrored
nodes and orthogonalizes it against the inverse-transpose vertex normal.
Without TANGENT, the importer sums UV gradients over indexed triangles
and computes a sign per vertex. Split mirrored seams before export. This
fallback does not reproduce the exact MikkTSpace weighting. Degenerate
frames retain the geometric shading normal. No material scan runs per frame.

The additional import traversal only runs on mapped primitives. Authored
tangents need one read per vertex. Reconstruction needs all incident faces
and a vertex pass for the shared sums (24 temporary bytes per vertex in
one batch), avoiding triangle expansion. Limits remain 2 million vertices
and 2 million faces total. Each mapped vertex adds 4 bytes per CPU/GPU copy.
At a pose miss the VS reads that word from the material buffer using the
indexed vertex ID. The software path transforms the same values alongside
positions, with 16 scratch bytes per mapped vertex. Both paths interpolate
and re-orthogonalize before applying the tangent frame. The pose cache
stores the perturbed normal in its existing two bytes, so sun changes still
reuse it. A hit never samples normal maps. Asset and device invalidation
are unchanged. The import and GPU checks exercise generated/explicit
tangents, mirror signs, degenerate UVs, strength, remap and depth coverage.

Samples take 16 bytes for depth, surface, base RGB and padding. The surface word holds the
base palette index, surface values and a 2-byte octahedral normal. After
depth selection the shared lighting formula evaluates directional diffuse,
sky fill and a broad or narrow highlight driven by roughness and metallic.
The light follows the game sun opposite the projected shadow, even if an
individual vehicle casts no shadow. Sun changes invalidate the final picture
only. Transparency,
optional clearcoat and other material extensions are not evaluated.

### Emission and visibility

The importer converts linear emissiveFactor and an optional embedded
emissiveTexture (sRGB, TEXCOORD_0) into display RGB. An absent or zero
factor yields no light. KHR_materials_emissive_strength scales radiance.
Above 1, normalize the peak for display and pack its excess brightness
as Q4.4 for bloom (up to 15.9375). The independent light color does not
replace the albedo, normal map, or player ramp. The mask follows the mesh
through its UVs and locomotor transform without per-unit texture work.

The last word of the existing 16-byte depth sample stores lamp RGB and
gain. Only front samples contribute at resolve. Average display RGB over
four subsamples, carrying the maximum active gain per pixel. This is a
coverage approximation for tiny or mixed lamps. An opaque visible sample
uses screen blending after ambient shading and before unit tint. Bloom
uses only the lamp channel, independent of selection tint. Scene alpha,
shroud, depth and the original visibility and blend paths still apply.
To keep a warm lamp from turning blue, the raster compensates its core
for the final per-channel daylight tint, limited by display headroom.
The GPU and RGB565 replay use the same integer conversion. The lamp
remains visible without bloom. It does not light nearby terrain.
Standalone software and special blends retain their palette behavior.

One packed word per luminous texture pixel shares the import budget.
The existing per-binding conversion visits each texel once using a lookup
table. At import each part counts emitting batches. On a pose miss the
existing bounded part and sample traversals resolve the mask without a
second draw, dispatch or Map. Only models containing emitters interleave
one additional 32-bit word after each RGB word. This costs at most 256 KiB
per cached image or clipped draw, plus 256 KiB each for shared compute
output and staging. Interleaving keeps clipping, publication, replay and
eviction on one stride. No new global scan or light list is maintained.

The resolved pixel is 0xIIRRGGBB. The index chooses the original remap
for 16..31 and supplies the software and special-blend fallback. Ordinary
DX11 indexed draws use the average of visible non-team color samples.
The scene applies its shaded neutral palette entry, normalized by the
unshaded reference brightness, per channel before unit tint. RGB888 keeps
8 bits per channel. RGB565 rounds to the legacy output precision. The
existing CPU replay of queued GPU draws reconstructs the RGB565 result.
The standalone software renderer continues to use indices.

The companion is scoped to one Bit_Blit call. Only a matching indexed
source with valid row bounds can attach it. Copying the visible rectangle
into the frame stream costs four bytes per pixel, eight with emission
(up to 256 or 512 KiB respectively per draw).
A single contiguous copy handles full rows, otherwise only the clipped
rows are copied. Retaining a raw pointer would race eviction before replay.
A cached picture uses one extra word per pixel for RGB and optionally
one for emission (up to 8 or 16 MiB across 32 pictures per model). No scan of other sprites or new GPU binding is needed.
The RGB888 scene fixture checks two close colors with identical fallback
indices, player recoloring and depth rejection on both output paths.

The game still uses Voxel=yes to identify a 3D vehicle. The GLB resource is
associated with the type outside the save layout. The loader publishes all
parts together and drops the association before reloading or freeing art.
Missing files and unsupported imports use the existing VXL/HVA loader.
Network games and unsupported vehicle modes always use original assets.
Use -LOG and check Debug/debug.log for "direct mesh" (import), "indexed
triangles drawn" (first draw) or "fallback to VXL". No DLL is required.

## Rendering and cost

During GPU sprite capture the game borrows the presenter's device and
immediate context. Windows SDK FXC builds the embedded mesh.hlsl vertex and
pixel shaders plus the two resolve.hlsl compute kernels. The DX11.1 context
state is isolated once per missed picture and restored after the last pass.
Each part gets immutable vertex and index buffers and a material buffer. The model shares a palette texture.
Geometry, texture arrays and CPU copies of the resolved images belong to
the model on the current device. Releasing the art or retiring the device
invalidates the corresponding caches. Device switching reinitializes them.

On feature level 11 or higher, each changed part writes depth and surface
samples into a reusable texture array slice via the 512x512 scratch target.
Slices are rounded up to 32 texels, including a cleared margin. Each array
grows only when needed, to a maximum of 4 MiB of sample data and 64 slices.
Growth drops the old lookup but retains monotonically increasing pose IDs.
The GPU picks the closest of up to three parts per subpixel for color.
For shadows it draws every selected opaque mesh independently into a common
640 by 640 R8 target without depth testing. An orthographic projection
recovers world height from view Y and Z and casts along the game sun.
Coverage is the union of four subpixels, packed with color in one buffer.
A miss reads back the packed RGB/index picture, optional emission and optional ground mask with
one synchronous Map, retaining the normal CPU replay, clipping and lighting
contract. A per-model LRU retains up to 96 composites within 8 MiB of pixel
payload. A hit avoids draws, dispatches and readback even after layer eviction.
The key includes ordered part IDs and their exact matrices. A hit also checks
the sun direction and shadow time before returning the final image. A changed
turret retains hull color samples. On a changed sun angle the engine reuses
the color geometry samples and draws a fresh silhouette.

On older feature levels or compute failure the DX11 per-part readback path
and CPU compositor are retained. If no compatible graphics context is
available the CPU also projects the triangles. Check the first draw log
for hull, turret and composite backend names. The ordinary VXL path remains
independent.

Run yr_glb_check hardware or yr_glb_check warp to test occlusion, negative
depth, palette coverage, context restoration, eviction, atlas growth and
device reset. Supplying the sample gtnk.glb path also compares the images
(both index and RGB) and shadow masks of the two DX11 paths for 33 poses with a test palette.
Timings include first use, 32 changed poses and 10,000 repeated lookups.
They exclude game logic and final battlefield composition.

The orthographic projection interpolates depth and normal lighting at four sample positions
per pixel. The compositor tests all visible parts against the same sample
depths before choosing a palette index. The shadow uses the full geometry,
including triangles occluded by the turret in the camera view. Ground
bounds are computed from projected part bounds, clipped to 320 by 320.
Both paths use a 1/32 pixel vertex grid. The receiver is a flat plane at
the object's origin. Slopes and cliff wrapping remain approximate.
Palette remap, tint, shroud,
clipping and world Z gradients are applied by the normal indexed sprite
compositor (DX11 scene replay or software). There is no VXL pose, voxel
projection shader or runtime shader compilation in this path. The first
appearance of a large mesh or several simultaneous uncached turns can
still stall the rendering thread during geometry upload and readback.

Name resolution and parent collection happen once per art load. The loader
limits inputs to 64 MiB binary, 4 MiB JSON, 4096 nodes, 64 ancestor levels,
256 materials, 512 batches per part, 2 million selected vertices and 2 million
triangles. All referenced vertices must be transformed to compute true bounds.
A part may span 192 units per axis, with 1–4096 rigid motion frames. Imported
geometry is shared by the type, not copied per tank. Load trusted assets only.

On the fallback path each part uses a full matrix key, including HVA pose and hull tilt, with
an LRU capped at 64 entries and 4 MiB of sample payload. Rasterization clips
to 256 by 256 with a CPU limit of 32 million bounding samples per part. A second
32-slot direct-mapped cache stores the composite by per-part generation and
shadow time. On a miss with shadows enabled the CPU fallback transforms
each selected vertex and rasterizes opaque indexed triangles with the
top-left rule. Camera samples alone omit hidden geometry. Work is bounded
by the import limits and 32 million shadow bounding samples per composite.
The fallback borrows the source part only within the owning type's pose
cache lifetime. No second model copy or per-instance cache is needed.
Color scheme and game surface addresses never enter the cached image.
A five-minute shadow change reuses the camera layers. Both cache levels
are destroyed with the type's art. There is no scan of units or type lists.
