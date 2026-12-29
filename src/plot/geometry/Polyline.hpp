#pragma once

/// @file Polyline.hpp
/// @brief Geometry for thick, smoothly joined lines.

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/VertexArray.hpp>

#include <span>

namespace gc::plot {

/// Appends triangles for a polyline of the given @p width to @p triangles,
/// which must use sf::PrimitiveType::Triangles.
///
/// Adjacent segments share mitred joins, so curves sampled densely look
/// continuous. Miters are limited to avoid spikes at sharp corners.
void append_thick_polyline(sf::VertexArray& triangles, std::span<const sf::Vector2f> points,
                           float width, sf::Color color);

}  // namespace gc::plot
