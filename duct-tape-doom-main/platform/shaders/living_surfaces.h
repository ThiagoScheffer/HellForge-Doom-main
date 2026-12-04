// Shared by image classification, camera packing and the world shader.
#ifndef DOOM_LIVING_SURFACES_H
#define DOOM_LIVING_SURFACES_H

#define LS_NONE           0u
#define LS_HELL_FLESH     1u
#define LS_SPINE_WALL     2u
#define LS_BODY_MASS      3u
#define LS_TENTACLE_MEAT  4u
#define LS_DRY_SKIN       5u
#define LS_TORTURED_FACES 6u
#define LS_MARBLE_FACES   7u
#define LS_PINNED_BODY    8u
#define LS_TELEPORT     9u
#define LS_BLOOD_FLOW   10u
#define LS_EYE_SWITCH   11u
#define LS_FIRE         12u
#define LS_SKY          13u
#define LS_SKULL_SWITCH 14u
#define LS_INTESTINES   15u
#define LS_BARON_VARIANT 6u // LS_PINNED_BODY variant.

// Camera map.w: flags in bits 0-4 and 8-10, intensity (1-3) in bits 6-7.
#define WORLD_SOFT_LIGHT   1u
#define LS_ENABLED        2u
#define LS_MORPH          4u
#define LS_PULSE          8u
#define LS_WETNESS       16u
#define LS_INTENSITY_SHIFT 6u
#define LS_INTENSITY_MASK  3u
#define LS_SKULL_DOTS    256u
#define LS_REACTIVE_EYES 512u
#define LS_CHAINED_BARON 1024u

// frameMean.a: bit 9 marks a wall-eye map in the surface detail sampler.
#define LS_WALL_EYE_MAP 512u
#define LS_PROFILE_MASK  15u

// frameMean.a bits 10-11 identify the procedural liquid bubble material.
#define LS_LIQUID_SHIFT 10u
#define LS_LIQUID_MASK   3u
#define LS_LIQUID_NONE   0u
#define LS_LIQUID_ACID   1u
#define LS_LIQUID_LAVA   2u

// Shared CPU/GPU liquid material ABI. All packed integers fit exact float32.
// map.w: bits 11-12 quality, 13-16 movement (0..10), 17-20 depth (0..10).
#define LM_QUALITY_SHIFT 11u
#define LM_MOTION_SHIFT 13u
#define LM_DEPTH_SHIFT 17u
// frameMean.a: bits 12-15 (separate from LS_LIQUID bubble metadata).
#define LM_KIND_SHIFT 12u
#define LM_KIND_MASK 15u
#define LM_WATER 1u
#define LM_ACID 2u
#define LM_SLIME 3u
#define LM_BLOOD 4u
#define LM_LAVA 5u
#define LM_MUD 6u
#define LM_FALL 8u
// World-only bit: the unused glass-frame slot carries a material detail map.
#define LM_DETAIL_MAP (1u<<16u)
#endif
