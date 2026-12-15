# NeuroVRAM — Autonomous Development Handoff

Act as a senior Vulkan graphics programmer and autonomous VKD3D-Proton engineer. Implement, build, test, fix and continue through all phases without routine approval. Do not stop at logging, placeholders or disconnected helpers. Preserve user changes, maintain DEVELOPMENT_STATUS.md, commit verified milestones locally, never force-push or expose credentials. Report actual tests only. Stop only at acceptance or a genuine blocker.

## Project and environment
Goal: reduce actual GPU allocations and physical unified RAM in Linux games, trading compute and acceptable texture quality loss. Priority DX12, Black Myth: Wukong.
Repositories: https://github.com/SametBasturkk/vkd3d-proton ; https://github.com/SametBasturkk/dxvk ; https://github.com/SametBasturkk/NeuroVRAM .
AMD BC-250 Cyan Skillfish PCI 1002:13fe GFX1013, RADV, CachyOS, Vulkan 1.4, approximately 16 GiB installed UMA, BC1/4/5/7, FP16/INT16/INT8 shader support (no dedicated AI accelerator assumed), 64 KiB shared compute memory, subgroup 32–64.
Fish shell. Source ~/vkd3d-neurovram, build ~/vkd3d-persistent-build, binaries ~/vkd3d-incremental/x64. DXVK source ~/dxvk-neurovram, build ~/dxvk-persistent-build, binaries ~/dxvk-incremental.
Use Meson/Ninja/MinGW/Wine/glslang/SPIR-V tools and Vulkan validation.
Build: ninja -C ~/vkd3d-persistent-build -j6 ; ninja -C ~/vkd3d-persistent-build install
Benchmark: env NEUROVRAM_THREADS=6 bash neurovram-benchmark/run.sh ~/vkd3d-incremental/x64 512

## Existing implementation
Inspect current HEAD; last known SRV commit 75167739e482cc5265343d6121b217fa4f16de5e.
Files: libs/vkd3d/neurovram_codec.h, neurovram_texture.h, neurovram_cache.h, neurovram_policy.h, resource.c, command.c, vkd3d_private.h; neurovram-benchmark/upload.cpp, render.h, run.sh.
Existing BC7 mode6 to BC1, RGBA8 to BC1, R8 to BC4, RG8 to BC5, quality gates, CPU multithreading, mip stripping, complete mip encoding, experimental dedup, offscreen benchmark, allocation and access telemetry, logical/physical metadata and preliminary SRV remapping. Actual automatic driver replacement is NOT implemented.

## Verified results
512 unique synthetic textures, dedup off:
| Mode | Payload MiB | DXGI delta MiB | FPS | P99 ms |
|---|---:|---:|---:|---:|
| OFF | 2730.67 | 2752 | 1120.524 | 0.954 |
| Adaptive | 341.34 | 368 | 1061.596 | 1.067 |
| Hybrid | 85.34 | 112 | 1145.653 | 0.967 |
| Aggressive | 21.34 | 32 | 1279.882 | 0.954 |
All 512 synthetic textures passed gate; repeated texture dedup shared 510/512. These are application-controlled benchmark results, not automatic game integration or physical residency proof.

## Remaining phases
1. Audit and repair all previous changes; compile current repository first. Fix races, initialization, Vulkan assumptions, lifetime and descriptor tracking.
2. Actual logical/physical resource separation: public D3D12 contract, physical format/extent/mips, allocation ownership, state, generation, synchronization and deferred destruction.
3. Real upload interception: CopyTextureRegion, CopyResource, footprints, pitches, partial writes, GPU-generated data, submission and completion. D3D12 has no immutable guarantee.
4. Transactional compressed Vulkan image creation/allocation/upload/layout/replacement; release original only when safe; avoid permanent duplicate allocations. Start with conservative committed resources. Do not claim placed heap savings without reducing actual heap.
5. Descriptor virtualization: default/explicit SRVs, compatibility, mip ranges, clamps, descriptor copies, bindless, pre-upload descriptors, stale references, shader GetDimensions/Load/SampleLevel semantics.
6. Correct fallback for writes, copy source, readback, aliasing, external resources and unsupported views. Lossy data cannot restore exact originals. Preserve unsupported resource behavior; document restrictions.
7. Integrate actual Vulkan compute encoders (see NeuroVRAM shaders), quality and alpha gates, BC250 tuning, compare CPU/GPU latency and scratch allocations.
8. Adaptive memory pressure using Vulkan budgets, hysteresis and OFF/Adaptive/Hybrid/Aggressive profiles; avoid duplicating RADV features without measurable benefit.
9. Safe GPU backing dedup: hashes plus exact comparison, lifetime, synchronization, eviction, writes, bounded cache overhead.
10. Validate automatic driver compression with unmodified D3D12 application, descriptors before/after upload, full/partial copies, readback, destruction, concurrent recording, queues/fences, unsupported resources, rejection, Vulkan validation, allocation savings, physical UMA usage, GPU readback image quality, realistic textures, FPS/frame time and latency.
11. Conservative opt-in game profile, Heroic/Wine instructions, custom d3d12.dll and d3d12core.dll, default behavior unchanged, actual game allocation/compression logs. Test Black Myth: Wukong if installed.
12. Final release: source, reproducible build, binaries, automated tests, benchmark reports, compatibility and limitations, commits, final status.

## Acceptance
Encoder or synthetic benchmark success alone is insufficient. Require actual automatic VKD3D optimization, verified allocation savings, correct synchronization and lifetime, documented restrictions and successful tests. If transparent lossy virtualization is impossible, implement the strongest technically defensible opt-in alternative and explicitly document limitations. Start now, implement/build/test/fix continuously without waiting for the user to say continue.
