// Filipe Martins 01/05/2025
#pragma once
#include <cstdint>
#include <valarray>


namespace dimebag
{
// Concept Template
template <typename T>
concept VectorType = std::integral<T> || std::floating_point<T>;

// Forward Declarations
template <VectorType T>
struct Vector4;


//region Vector 2D
template <VectorType T>
struct Vector2
{
    T x, y;

    // Don't modify the object directly with + and -
    Vector2 operator-(const Vector2& other) const;
    Vector2 operator+(const Vector2& other) const;

    // Here we can modify the object directly with += and -=
    Vector2& operator+=(const Vector2& other);
    Vector2& operator-=(const Vector2& other);
};
//endregion

//region Vector 3D
template <VectorType T>
struct Vector3
{
    T x, y, z;

    // Don't modify the object directly with + and -
    Vector3 operator-(const Vector3& other) const;
    Vector3 operator+(const Vector3& other) const;

    // Here we can modify the object directly with += and -=
    Vector3& operator+=(const Vector3& other);
    Vector3& operator-=(const Vector3& other);

    // Multiplication by scalar
    Vector3 operator*(T scalar) const;
    Vector3& operator*=(T scalar);


    [[nodiscard]]
    Vector3<float> normalize() const;
    static Vector3<float> vec3_rotate_x(Vector3 v, float angle);
    static Vector3<float> vec3_rotate_y(Vector3 v, float angle);
    static Vector3<float> vec3_rotate_z(Vector3 v, float angle);

    Vector3 crossProduct(const Vector3& v2);
    float dotProduct(const Vector3& v2);

    Vector3 subtract(const Vector3& v2);
    Vector3 add(const Vector3& v2);

    [[nodiscard]]
    Vector4<float> toV4() const;
};
//endregion

//region Vector 4D
template <VectorType T>
struct Vector4
{
    T x, y, z, w;

    // Don't modify the object directly with + and -
    Vector4 operator-(const Vector4& other) const;
    Vector4 operator+(const Vector4& other) const;

    // Here we can modify the object directly with += and -=
    Vector4& operator+=(const Vector4& other);
    Vector4& operator-=(const Vector4& other);

    [[nodiscard]]
    Vector4<float> normalize() const;

    [[nodiscard]]
    Vector4<float> normalizeXYZ() const;

    [[nodiscard]]
    Vector3<float> toV3() const;

    [[nodiscard]]
    Vector2<float> toV2() const;
};
//endregion


using v4 = Vector4<float>;
using v4i = Vector4<uint32_t>;
using v3 = Vector3<float>;
using v3i = Vector3<uint32_t>;
using v2 = Vector2<float>;
using v2i = Vector2<uint32_t>;
}
