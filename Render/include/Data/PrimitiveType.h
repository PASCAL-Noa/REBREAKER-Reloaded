/**
 * @file PrimitiveType.h
 * @brief Geometric primitive topologies for custom vertex array rendering.
 */
#pragma once

/**
 * @enum PrimitiveType
 * @ingroup Render
 * @brief Specifies how vertices submitted to @ref Renderer::DrawVertices are assembled into geometry.
 */
enum class PrimitiveType
{
    Points,        ///< Individual disconnected point sprites.
    Lines,         ///< Disconnected line segments (pairs of vertices).
    LineStrip,     ///< Continuous connected polyline.
    Triangles,     ///< Disconnected triangles (triplets of vertices).
    TriangleStrip  ///< Connected strip of triangles sharing consecutive edges.
};
