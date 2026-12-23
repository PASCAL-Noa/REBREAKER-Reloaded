/**
 * @file Vector2.h
 * @brief 2D integer and floating-point mathematical vector types.
 */
#pragma once
#include <cmath>

/**
 * @struct Vector2i
 * @ingroup Math
 * @brief 2D signed integer vector supporting component-wise arithmetic and equality checks.
 */
struct Vector2i
{
    int X = 0; ///< Horizontal integer component.
    int Y = 0; ///< Vertical integer component.

    /** @brief Vector addition. @param other Right-hand vector. @return Component-wise sum. */
    Vector2i  operator+(const Vector2i& other) const { return { X + other.X, Y + other.Y }; }
    /** @brief Vector subtraction. @param other Right-hand vector. @return Component-wise difference. */
    Vector2i  operator-(const Vector2i& other) const { return { X - other.X, Y - other.Y }; }
    /** @brief Scalar multiplication. @param scalar Integer factor. @return Scaled vector. */
    Vector2i  operator*(int scalar) const { return { X * scalar, Y * scalar }; }
    /** @brief Scalar integer division. @param scalar Non-zero integer divisor. @return Divided vector. */
    Vector2i  operator/(int scalar) const { return { X / scalar, Y / scalar }; }
    /** @brief Compound addition. @param other Vector to add. @return Reference to `*this`. */
    Vector2i& operator+=(const Vector2i& other);
    /** @brief Compound subtraction. @param other Vector to subtract. @return Reference to `*this`. */
    Vector2i& operator-=(const Vector2i& other);
    /** @brief Compound scalar multiplication. @param scalar Multiplier. @return Reference to `*this`. */
    Vector2i& operator*=(int scalar);
    /** @brief Compound scalar division. @param scalar Non-zero divisor. @return Reference to `*this`. */
    Vector2i& operator/=(int scalar);
    /** @brief Equality comparison. @param other Vector to compare. @return `true` if equal. */
    bool      operator==(const Vector2i& other) const { return X == other.X && Y == other.Y; }
    /** @brief Inequality comparison. @param other Vector to compare. @return `true` if different. */
    bool      operator!=(const Vector2i& other) const { return !(*this == other); }
};

/**
 * @struct Vector2f
 * @ingroup Math
 * @brief 2D single-precision floating-point vector supporting arithmetic, length, normalization, and dot product.
 */
struct Vector2f
{
    float X = 0.0f; ///< Horizontal floating-point component.
    float Y = 0.0f; ///< Vertical floating-point component.

    /** @brief Vector addition. @param other Right-hand vector. @return Component-wise sum. */
    Vector2f                operator+(const Vector2f& other) const { return { X + other.X, Y + other.Y }; }
    /** @brief Vector subtraction. @param other Right-hand vector. @return Component-wise difference. */
    Vector2f                operator-(const Vector2f& other) const { return { X - other.X, Y - other.Y }; }
    /** @brief Scalar multiplication. @param scalar Multiplier. @return Scaled vector. */
    Vector2f                operator*(float scalar) const { return { X * scalar, Y * scalar }; }
    /** @brief Scalar division. @param scalar Non-zero divisor. @return Divided vector. */
    Vector2f                operator/(float scalar) const { return { X / scalar, Y / scalar }; }
    /** @brief Compound addition. @param other Vector to add. @return Reference to `*this`. */
    Vector2f&               operator+=(const Vector2f& other);
    /** @brief Compound subtraction. @param other Vector to subtract. @return Reference to `*this`. */
    Vector2f&               operator-=(const Vector2f& other);
    /** @brief Compound scalar multiplication. @param scalar Multiplier. @return Reference to `*this`. */
    Vector2f&               operator*=(float scalar);
    /** @brief Compound scalar division. @param scalar Non-zero divisor. @return Reference to `*this`. */
    Vector2f&               operator/=(float scalar);
    /** @brief Exact floating-point equality comparison. @param other Vector to compare. @return `true` if equal. */
    bool                    operator==(const Vector2f& other) const { return X == other.X && Y == other.Y; }
    /** @brief Inequality comparison. @param other Vector to compare. @return `true` if different. */
    bool                    operator!=(const Vector2f& other) const { return !(*this == other); }
    /** @brief Computes squared Euclidean magnitude @f$ X^2 + Y^2 @f$. @return Squared length. */
    [[nodiscard]] float     LengthSquared() const { return X * X + Y * Y; }
    /** @brief Computes Euclidean magnitude @f$ \sqrt{X^2 + Y^2} @f$. @return Vector length. */
    [[nodiscard]] float     Length() const { return std::sqrt(LengthSquared()); }
    /// @brief Normalizes this vector in place (no-op if length is near zero).
    void                    Normalize();
    /** @brief Returns a unit-length copy of this vector (or `(0, 0)` if zero-length). @return Normalized vector. */
    [[nodiscard]] Vector2f  Normalized() const;
    /** @brief Computes the 2D scalar dot product @f$ \vec{a} \cdot \vec{b} @f$. @param other Second vector. @return Dot product. */
    [[nodiscard]] float     Dot(const Vector2f& other) const { return X * other.X + Y * other.Y; }
};
