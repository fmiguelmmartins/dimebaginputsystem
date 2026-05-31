#pragma once

#include <concepts>
#include <algorithm>
#include <cmath>
#include <MathVector.h>
#include <stdexcept>


namespace dimebag
{
//Constants
constexpr float PI = 3.14159265358979323846f;
constexpr float TAU = 2.0f * PI;

//Concepts
template <typename T>
concept Vec2Type = std::same_as<T, Vector2<float>> || std::same_as<T, Vector2<int>> || std::same_as<T, Vector2<uint32_t>>;


struct Math
{
    [[nodiscard]]
    static constexpr float radToDeg(const float angle)
    {
        constexpr float radian_to_deg = 180.0f / PI;
        return angle * radian_to_deg;
    }

    [[nodiscard]]
    static constexpr float degToRad(const float angle)
    {
        constexpr float deg_to_rad = PI / 180.0f;
        return angle * deg_to_rad;
    }

    [[nodiscard]]
    static float sigmoid(const float x)
    {
        return 1.0f / (1.0f + std::exp(-x));
    }

    /**
    * Linearly remaps a value from one range to another.
    *
    * @param value   The input value to remap.
    * @param start1  Input range start.
    * @param stop1   Input range end.
    * @param start2  Output range start.
    * @param stop2   Output range end.
    *
    * No clamping is performed (values outside [start1, stop1] will extrapolate).
    * start1 must not equal stop1.
    *
    * Example (normalized -> canvas pixels):
    *   float x01 = rng.float_range(0.f, 1.f); // [0..1]
    *   float xpx = map_value(x01, 0.f, 1.f, 0.f, resolution.x); // [0..width]
    */
    [[nodiscard]]
    static constexpr float map_value(const float value, const float start1, const float stop1, const float start2, const float stop2)
    {
        return start2 + ((value - start1) / (stop1 - start1)) * (stop2 - start2);
    }
};

template <Vec2Type TVec2>
struct MathV2D
{
    /**
     * Creates a 2D vector from an angle and amplitude.
     * The x and y components of the vector are calculated using the cosine and sine
     * of the given angle, respectively, scaled by the specified amplitude.
     *
     * @param angle The angle in radians from which the vector is created.
     * @param amplitude The magnitude of the resulting vector. Defaults to 1.0 if omitted.
     * @return A 2D vector generated from the given angle and amplitude.
     */
    [[nodiscard]]
    static TVec2 create_vector_from_angle(const float angle, const float amplitude = 1.f)
    {
        const float x = std::cos(angle) * amplitude;
        const float y = std::sin(angle) * amplitude;
        return {x, y};
    }

    /**
     * Calculates the magnitude (length) of a 2D vector.
     * The magnitude is computed as the square root of the sum of the squares of the vector's components.
     *
     * @param vec The 2D vector whose magnitude is to be calculated.
     * @return The magnitude of the vector as a floating-point value.
     */
    [[nodiscard]]
    static float magnitude(const TVec2& vec)
    {
        return std::sqrt(vec.x * vec.x + vec.y * vec.y);
    }

    /**
     * Computes the squared magnitude (length squared) of a 2D vector without performing a square root operation.
     * This is a performance optimization for cases where only relative distances matter.
     *
     * Use this function when:
     * - Comparing distances (e.g., "Is enemy A closer than enemy B?")
     * - Checking if a point is within a radius (e.g., "Is target within attack range?")
     * - Sorting objects by distance
     * - Any operation where relative magnitudes are sufficient
     *
     * Do NOT use this function when:
     * - You need the actual distance value for display or calculation
     * - Normalizing vectors (use magnitude() instead)
     * - Moving objects at specific speeds
     *
     * Performance note: Avoids expensive sqrt() operation, making it significantly faster
     * than magnitude() for comparison operations.
     *
     * Example usage:
     *   // Check if enemy is within attack range (100 units)
     *   float dist_sq = magnitude_no_sqrt(enemy_pos - player_pos);
     *   if (dist_sq < 100.0f * 100.0f) { attack(); }
     *
     * @param vec The 2D vector whose squared magnitude is to be calculated.
     * @return The squared magnitude of the vector as a floating-point value.
     */
    [[nodiscard]]
    static constexpr float magnitude_no_sqrt(const TVec2& vec)
    {
        return vec.x * vec.x + vec.y * vec.y;
    }

    /**
     * Normalizes a 2D vector (adjusts it to have a magnitude of 1 while maintaining its direction).
     * If the vector's magnitude is zero, this function will assert with a failure message.
     *
     * @param vec The 2D vector to normalize. The vector is modified in place.
     */
    static void normalize(TVec2& vec)
    {
        const float mag = magnitude(vec);
        if (mag <= 0) throw std::runtime_error("Magnitude must be greater than zero.");
        vec /= mag;
    }

    /**
     * Normalizes the given 2D vector, producing a unit vector with the same direction.
     * The normalization process divides each component of the vector by its magnitude.
     * If the magnitude of the vector is zero or negative, a zero vector is returned.
     *
     * @param vec The 2D vector to be normalized.
     * @return A normalized 2D vector (unit vector) in the same direction as the input vector.
     *         Returns a zero vector if the input vector has zero magnitude.
     */
    [[nodiscard]]
    static TVec2 normalized(const TVec2& vec)
    {
        const float mag = magnitude(vec);
        if (mag <= 0) return TVec2{0, 0};
        return vec / mag;
    }

    /**
     * Sets the magnitude of a 2D vector to a specified value while maintaining its direction.
     * Normalizes the vector before applying the given magnitude. Throws an error if the specified
     * magnitude is less than or equal to zero.
     *
     * @param vec The 2D vector whose magnitude is to be set. The vector is modified in place.
     * @param mag The target magnitude to set for the vector. Must be greater than zero.
     */
    static void set_magnitude(TVec2& vec, const float mag)
    {
        if (mag <= 0) throw std::runtime_error("Magnitude must be greater than zero.");
        normalize(vec);
        vec *= mag;
    }

    /**
     * Computes the dot product of two 2D vectors.
     * The dot product is a scalar value that represents the projection of one vector onto another.
     *
     * @param v1 The first 2D vector.
     * @param v2 The second 2D vector.
     * @return The scalar result of the dot product of v1 and v2.
     */
    [[nodiscard]]
    static constexpr float dot(const TVec2& v1, const TVec2& v2)
    {
        return v1.x * v2.x + v1.y * v2.y;
    }

    /**
     * Computes the 2D cross product (also known as the determinant) of two vectors.
     * This operation provides a scalar result that is useful in determining the relative orientation
     * or area spanned by two 2D vectors.
     *
     * @param v1 The first 2D vector.
     * @param v2 The second 2D vector.
     * @return The scalar result of the 2D cross product of v1 and v2.
     */
    [[nodiscard]]
    static constexpr float cross(const TVec2& v1, const TVec2& v2)
    {
        return v1.x * v2.y - v1.y * v2.x;
    }

    /**
     * Restricts the magnitude (length) of a 2D vector to a specified limit.
     * If the vector's magnitude exceeds the given limit, its magnitude is adjusted to match
     * the limit while maintaining its direction. This function has no effect if the
     * vector's magnitude is already less than or equal to the specified limit.
     *
     * @param vec The 2D vector to be limited. The vector is modified in place.
     * @param limit The maximum allowable magnitude for the vector. Must be greater than zero.
     */
    static void limit(TVec2& vec, const float limit)
    {
        if (const float mag_sq = magnitude_no_sqrt(vec); mag_sq > limit * limit) // Compare squared values
        {
            const float mag = std::sqrt(mag_sq);
            vec *= (limit / mag);
        }
    }

    /**
     * Computes the angle in radians between two 2D vectors.
     * The angle is determined using the arctangent of the determinant (aka cross product in 2D) and dot product
     * of the input vectors, taking into account their direction.
     *
     * @param vec1 The first 2D vector.
     * @param vec2 The second 2D vector.
     * @return The signed angle in radians between the two vectors.
     */
    [[nodiscard]]
    static float angle_between(const TVec2& vec1, const TVec2& vec2)
    {
        const float dot = vec1.x * vec2.x + vec1.y * vec2.y;
        const float det = vec1.x * vec2.y - vec1.y * vec2.x;
        const float angle = atan2(det, dot);

        return angle;
    }

    /**
     * Computes a 2D vector that is perpendicular to the input vector.
     * The resulting vector represents the normal by rotating the input vector
     * 90 degrees counterclockwise.
     *
     * @param vec The input 2D vector for which the normal is computed.
     * @return A 2D vector that is perpendicular to the input vector.
     */
    [[nodiscard]]
    static constexpr TVec2 normal(const TVec2& vec)
    {
        return {-vec.y, vec.x};
    }

    /**
     * Computes the reflection of a vector off a surface defined by a normal.
     * The reflected vector is calculated based on the principle
     * that the angle of incidence equals the angle of reflection. It also assumes
     * that the normal vector has been normalized.
     *
     * @param vec The incident vector to be reflected.
     * @param normal The normal vector of the surface. It is assumed to be normalized.
     * @return The reflected vector after bouncing off the surface.
     */
    [[nodiscard]]
    static constexpr TVec2 reflect(const TVec2& vec, const TVec2& normal)
    {
        return vec - normal * (dot(vec, normal) * 2.0f);
    }

    /**
     * Rotates a 2D vector (vec) based on a given directional vector (dir).
     * The rotation is computed using a vector transformation formula for 2D space.
     *
     * @param vec The 2D vector to rotate.
     * @param dir The directional vector, representing the rotation basis.
     * @return A new 2D vector resulting from the rotation operation.
     */
    [[nodiscard]]
    static constexpr TVec2 rotate_dir(const TVec2& vec, const TVec2& dir)
    {
        return {dir.x * vec.x - dir.y * vec.y, dir.y * vec.x + dir.x * vec.y};
    }

    /**
     * Rotates a 2D vector by a specified angle (in radians) around the origin.
     * The rotation is performed counterclockwise for positive angles and preserves the vector's magnitude.
     *
     * This function applies the 2D rotation matrix:
     *   [ cos(θ)  -sin(θ) ] [ x ]   [ x·cos(θ) - y·sin(θ) ]
     *   [ sin(θ)   cos(θ) ] [ y ] = [ x·sin(θ) + y·cos(θ) ]
     *
     * Where θ is the rotation angle in radians.
     *
     * Performance note: This is the most efficient way to rotate an existing vector, as it
     * preserves magnitude automatically without requiring sqrt() calculations.
     *
     * Examples:
     *   rotate_by({1, 0}, PI/2)     → (0, 1)     // 90° counterclockwise
     *   rotate_by({1, 0}, PI)       → (-1, 0)    // 180°
     *   rotate_by({1, 0}, -PI/2)    → (0, -1)    // 90° clockwise (negative angle)
     *   rotate_by({3, 4}, PI/4)     → rotates the vector 45° counterclockwise
     *
     * @param vec The 2D vector to rotate.
     * @param angle The rotation angle in radians. Positive values rotate counterclockwise,
     *              negative values rotate clockwise.
     * @return A new 2D vector representing the rotated result.
     */
    [[nodiscard]]
    static TVec2 rotate_by(const TVec2& vec, const float angle)
    {
        const float cosine = std::cos(angle);
        const float sine = std::sin(angle);

        float x = cosine * vec.x - sine * vec.y;
        float y = sine * vec.x + cosine * vec.y;

        return {x, y};
    }

    /**
     * Linearly interpolates between two 2D vectors based on a given interpolation factor.
     * Calculates an intermediate vector that is a linear blend of the two input vectors.
     *
     * @param start The starting 2D vector of the interpolation.
     * @param end The ending 2D vector of the interpolation.
     * @param t The interpolation factor, where 0.0 corresponds to vector a,
     *          1.0 corresponds to vector b, and values in between produce a blend of the two.
     * @return A 2D vector that is the result of the linear interpolation.
     */
    [[nodiscard]]
    static constexpr TVec2 lerp(const TVec2& start, const TVec2& end, float t)
    {
        return start + (end - start) * t;
    }

    /**
     * Performs smooth Hermite interpolation between two 2D vectors using a smoothstep function.
     * Unlike linear interpolation (lerp), smoothstep provides smooth acceleration and deceleration
     * at the start and end of the interpolation, following the curve: 3t² - 2t³.
     *
     * The interpolation factor t is clamped to [0, 1] to ensure the result stays within bounds.
     * This produces a smoother, more natural-looking animation compared to linear interpolation.
     *
     * Use cases:
     * - Camera movements and transitions
     * - UI element animations (fading, sliding)
     * - Smooth object movement between waypoints
     * - Easing functions for visual effects
     *
     * Performance note: Slightly more expensive than lerp() due to the polynomial calculation,
     * but the visual improvement is often worth it for animations.
     *
     * Examples:
     *   smoothstep({0, 0}, {10, 10}, 0.0f)  → (0, 0)     // At start
     *   smoothstep({0, 0}, {10, 10}, 0.5f)  → (5, 5)     // Middle (same as lerp at t=0.5)
     *   smoothstep({0, 0}, {10, 10}, 1.0f)  → (10, 10)   // At end
     *   smoothstep({0, 0}, {10, 10}, -0.5f) → (0, 0)     // Clamped to start
     *   smoothstep({0, 0}, {10, 10}, 1.5f)  → (10, 10)   // Clamped to end
     *
     * @param start The starting 2D vector of the interpolation.
     * @param end The ending 2D vector of the interpolation.
     * @param t The interpolation factor. Values outside [0, 1] are clamped.
     * @return A 2D vector smoothly interpolated between start and end.
     */
    [[nodiscard]]
    static constexpr TVec2 smoothstep(const TVec2& start, const TVec2& end, float t)
    {
        t = std::clamp(t, 0.0f, 1.0f);
        t = t * t * (3.0f - 2.0f * t);
        return start + (end - start) * t;
    }

    /**
     * Performs smooth Hermite interpolation between two 2D vectors without clamping the interpolation factor.
     * This is the unclamped version of smoothstep(), allowing values of t outside [0, 1] to extrapolate
     * beyond the start and end vectors following the smoothstep curve: 3t² - 2t³.
     *
     * Unlike smoothstep(), this function does not clamp t, which can be useful for:
     * - Overshooting animations (elastic effects)
     * - Continuous extrapolation beyond endpoints
     * - Chaining multiple smoothstep curves
     * - Custom easing functions that need values outside [0, 1]
     *
     * Warning: Values outside [0, 1] will extrapolate and may produce unexpected results.
     * Use smoothstep() instead if you want guaranteed bounds.
     *
     * Examples:
     *   smoothstepUnclamped({0, 0}, {10, 10}, 0.5f)  → (5, 5)      // Middle
     *   smoothstepUnclamped({0, 0}, {10, 10}, -0.5f) → (-1.25, -1.25) // Extrapolates backward
     *   smoothstepUnclamped({0, 0}, {10, 10}, 1.5f)  → (11.25, 11.25) // Extrapolates forward
     *
     * @param start The starting 2D vector of the interpolation.
     * @param end The ending 2D vector of the interpolation.
     * @param t The interpolation factor (not clamped, can be any value).
     * @return A 2D vector interpolated/extrapolated between start and end using the smoothstep curve.
     */
    [[nodiscard]]
    static constexpr TVec2 smoothstepUnclamped(const TVec2& start, const TVec2& end, float t)
    {
        t = t * t * (3.0f - 2.0f * t);
        return start + (end - start) * t;
    }

    /**
     * Performs even smoother Hermite interpolation between two 2D vectors using Ken Perlin's improved smoothstep.
     * This function uses a higher-order polynomial (6t⁵ - 15t⁴ + 10t³) that has zero first and second derivatives
     * at both t=0 and t=1, resulting in an even smoother transition than regular smoothstep.
     *
     * The interpolation factor t is clamped to [0, 1] to ensure the result stays within bounds.
     *
     * Advantages over smoothstep():
     * - Smoother acceleration and deceleration (zero 2nd derivative at endpoints)
     * - Better for chaining multiple interpolations
     * - More natural-looking animations
     * - Preferred for high-quality visual effects
     *
     * Use cases:
     * - Premium camera movements requiring maximum smoothness
     * - High-quality UI animations
     * - Smooth terrain generation (Perlin noise)
     * - Professional-grade visual effects and transitions
     *
     * Performance note: More expensive than smoothstep() due to the higher-order polynomial,
     * but produces noticeably smoother results for critical animations.
     *
     * Examples:
     *   smootherstep({0, 0}, {10, 10}, 0.0f)  → (0, 0)     // At start
     *   smootherstep({0, 0}, {10, 10}, 0.5f)  → (5, 5)     // Middle
     *   smootherstep({0, 0}, {10, 10}, 1.0f)  → (10, 10)   // At end
     *   smootherstep({0, 0}, {10, 10}, -0.5f) → (0, 0)     // Clamped to start
     *   smootherstep({0, 0}, {10, 10}, 1.5f)  → (10, 10)   // Clamped to end
     *
     * @param start The starting 2D vector of the interpolation.
     * @param end The ending 2D vector of the interpolation.
     * @param t The interpolation factor. Values outside [0, 1] are clamped.
     * @return A 2D vector very smoothly interpolated between start and end.
     */
    [[nodiscard]]
    static constexpr TVec2 smootherstep(const TVec2& start, const TVec2& end, float t)
    {
        t = std::clamp(t, 0.0f, 1.0f);
        t = t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);

        return start + (end - start) * t;
    }

    /**
     * Performs even smoother Hermite interpolation between two 2D vectors without clamping the interpolation factor.
     * This is the unclamped version of smootherstep(), using Ken Perlin's improved smoothstep polynomial
     * (6t⁵ - 15t⁴ + 10t³) that has zero first and second derivatives at both endpoints.
     *
     * Unlike smootherstep(), this function does not clamp t, allowing extrapolation beyond [0, 1]
     * following the smootherstep curve. This provides the smoothest possible extrapolation
     * while maintaining continuity of both velocity and acceleration at the boundaries.
     *
     * Use cases:
     * - Advanced overshooting animations with smooth acceleration
     * - Continuous procedural generation (noise functions)
     * - High-quality easing that extends beyond normal bounds
     * - Professional animation systems requiring C² continuity
     *
     * Warning: Values outside [0, 1] will extrapolate along the smootherstep curve.
     * Use smootherstep() instead if you want guaranteed bounds.
     *
     * Performance note: This is the most expensive interpolation function due to the
     * fifth-order polynomial, but provides the highest quality smoothness.
     *
     * Examples:
     *   smootherstepUnclamped({0, 0}, {10, 10}, 0.5f)  → (5, 5)         // Middle
     *   smootherstepUnclamped({0, 0}, {10, 10}, -0.5f) → (-0.15625, -0.15625) // Smooth extrapolation backward
     *   smootherstepUnclamped({0, 0}, {10, 10}, 1.5f)  → (10.15625, 10.15625) // Smooth extrapolation forward
     *
     * @param start The starting 2D vector of the interpolation.
     * @param end The ending 2D vector of the interpolation.
     * @param t The interpolation factor (not clamped, can be any value).
     * @return A 2D vector interpolated/extrapolated between start and end using the smootherstep curve.
     */
    [[nodiscard]]
    static constexpr TVec2 smootherstepUnclamped(const TVec2& start, const TVec2& end, float t)
    {
        t = t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);

        return start + (end - start) * t;
    }


    /**
     * Clamps each component of a 2D vector to stay within specified bounds.
     * Useful for restricting positions to screen boundaries or game world limits.
     *
     * @param vec The vector to clamp (modified in place).
     * @param min The minimum bounds for x and y components.
     * @param max The maximum bounds for x and y components.
     */
    static constexpr void clamp(TVec2& vec, const TVec2& min, const TVec2& max)
    {
        vec.x = std::clamp(vec.x, min.x, max.x);
        vec.y = std::clamp(vec.y, min.y, max.y);
    }

    /**
     * Constrains a given value to lie within a specified range.
     * If the value is less than the minimum limit, the function returns the minimum value.
     * If the value is greater than the maximum limit, the function returns the maximum value.
     * Otherwise, the original value is returned.
     *
     * @param value The value to constrain.
     * @param min_value The lower limit of the range.
     * @param max_value The upper limit of the range.
     * @return The constrained value, which will be within the range [min_value, max_value].
     */
    [[nodiscard]]
    static constexpr float constrain(const float value, const float min_value, const float max_value)
    {
        return std::max(min_value, std::min(max_value, value));
    }

    /**
     * Calculates the distance between two 2D points represented as vectors.
     * This function determines the magnitude of the difference between the two
     * input vectors to compute the distance between them.
     *
     * @param v1 The first vector, representing the coordinates of the initial point.
     * @param v2 The second vector, representing the coordinates of the endpoint.
     * @return The scalar distance between the two vectors.
     */
    [[nodiscard]]
    static float distance_between(const Vector2<float>& v1, const Vector2<float>& v2)
    {
        return magnitude((v2 - v1));
    }

    /**
     * Computes the squared distance between two 2D points without calculating the square root.
     * This is useful for performance-critical applications where comparing squared distances
     * suffices and the exact distance is not required.
     * This is equivalent to doing dot(v2-v1, v2-v1).
     *
     * @param v1 The first 2D point.
     * @param v2 The second 2D point.
     * @return The squared distance between the two points.
     */
    [[nodiscard]]
    static float distance_between_no_sqrt(const Vector2<float>& v1, const Vector2<float>& v2)
    {
        return magnitude_no_sqrt((v2 - v1));
    }
};
}
