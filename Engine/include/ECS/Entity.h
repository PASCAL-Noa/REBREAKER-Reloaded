/**
 * @file Entity.h
 * @brief Generational 32-bit ECS entity identifier type and bit-packing utilities.
 */
#pragma once
#include <cstdint>

/// @ingroup ECS
/// @brief Packed 32-bit entity handle storing a 20-bit index (low bits) and a 12-bit generation version (high bits).
using Entity = uint32_t;

/// @ingroup ECS
/// @brief Maximum number of simultaneously addressable entity slots (`1,000,000`).
constexpr Entity MAX_ENTITIES = 1000000;

/// @ingroup ECS
/// @brief Reserved sentinel value representing an invalid or uninitialized entity handle.
constexpr Entity NULL_ENTITY = 0xFFFFFFFF;

/// @ingroup ECS
/// @brief Bitmask isolating the 20-bit slot index from an @ref Entity handle.
constexpr uint32_t ENTITY_INDEX_MASK = 0xFFFFF;

/// @ingroup ECS
/// @brief Bitmask isolating the 12-bit generation version from an @ref Entity handle.
constexpr uint32_t ENTITY_VERSION_MASK = 0xFFF00000;

/// @ingroup ECS
/// @brief Bit shift for packing/unpacking the 12-bit entity version field.
constexpr uint32_t ENTITY_VERSION_SHIFT = 20;

/// @ingroup ECS
/// @brief Maximum generation counter value (`4095`) before wrapping back to `1`.
constexpr uint32_t MAX_ENTITY_VERSION = 0xFFF;

/**
 * @ingroup ECS
 * @brief Extracts the 20-bit slot index from an @ref Entity handle.
 * @param e Packed entity identifier.
 * @return Entity slot index.
 */
inline uint32_t GetEntityIndex(Entity e) { return e & ENTITY_INDEX_MASK; }

/**
 * @ingroup ECS
 * @brief Extracts the 12-bit generation version from an @ref Entity handle.
 * @param e Packed entity identifier.
 * @return Entity generation counter.
 */
inline uint32_t GetEntityVersion(Entity e) { return (e & ENTITY_VERSION_MASK) >> ENTITY_VERSION_SHIFT; }

/**
 * @ingroup ECS
 * @brief Packs a slot index and generation version into a single @ref Entity handle.
 * @param index 20-bit entity slot index.
 * @param version 12-bit generation counter.
 * @return Packed @ref Entity handle.
 */
inline Entity MakeEntity(uint32_t index, uint32_t version) { return (index & ENTITY_INDEX_MASK) | (((version & MAX_ENTITY_VERSION) << ENTITY_VERSION_SHIFT) & ENTITY_VERSION_MASK); }
