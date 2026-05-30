// Filipe Martins 01/05/2025
#include "MathVector.h"

namespace dimebag
{
//region Vector3D
template <VectorType T>
Vector3<T> Vector3<T>::operator-(const Vector3& other) const
{
    return {
        x - other.x,
        y - other.y,
        z - other.z
    };
}

template <VectorType T>
Vector3<T> Vector3<T>::operator+(const Vector3& other) const
{
    return {
        x + other.x,
        y + other.y,
        z + other.z
    };
}

template <VectorType T>
Vector3<T>& Vector3<T>::operator+=(const Vector3& other)
{
    x += other.x;
    y += other.y;
    z += other.z;
    return *this;
}

template <VectorType T>
Vector3<T>& Vector3<T>::operator-=(const Vector3& other)
{
    x -= other.x;
    y -= other.y;
    z -= other.z;
    return *this;
}

template <VectorType T>
Vector3<T> Vector3<T>::operator*(T scalar) const
{
    return {
        x * scalar,
        y * scalar,
        z * scalar
    };
}

template <VectorType T>
Vector3<T>& Vector3<T>::operator*=(T scalar)
{
    x *= scalar;
    y *= scalar;
    z *= scalar;

    return *this;
}

template <VectorType T>
Vector3<float> Vector3<T>::normalize() const
{
    const float magnitude = std::sqrt(x * x + y * y + z * z);

    if (magnitude == 0.0f)
        return {0.0f, 0.0f, 0.0f};

    return {
        x / magnitude,
        y / magnitude,
        z / magnitude
    };
}

template <VectorType T>
Vector3<float> Vector3<T>::vec3_rotate_x(const Vector3 v, const float angle)
{
    const Vector3<float> rotated_vector = {
        .x = static_cast<float>(v.x),
        .y = v.y * cosf(angle) - v.z * sinf(angle),
        .z = v.y * sinf(angle) + v.z * cosf(angle)
    };
    return rotated_vector;
}

template <VectorType T>
Vector3<float> Vector3<T>::vec3_rotate_y(const Vector3 v, const float angle)
{
    const Vector3<float> rotated_vector = {
        .x = v.x * cosf(angle) - v.z * sinf(angle),
        .y = static_cast<float>(v.y),
        .z = v.x * sinf(angle) + v.z * cosf(angle)
    };
    return rotated_vector;
}

template <VectorType T>
Vector3<float> Vector3<T>::vec3_rotate_z(const Vector3 v, const float angle)
{
    const Vector3<float> rotated_vector = {
        .x = v.x * cosf(angle) - v.y * sinf(angle),
        .y = v.x * sinf(angle) + v.y * cosf(angle),
        .z = static_cast<float>(v.z)
    };
    return rotated_vector;
}

template <VectorType T>
Vector3<T> Vector3<T>::crossProduct(const Vector3& v2)
{
    return {
        y * v2.z - z * v2.y,
        z * v2.x - x * v2.z,
        x * v2.y - y * v2.x
    };
}

template <VectorType T>
float Vector3<T>::dotProduct(const Vector3& v2)
{
    return x * v2.x + y * v2.y + z * v2.z;
}

template <VectorType T>
Vector3<T> Vector3<T>::subtract(const Vector3& v2)
{
    return {
        x - v2.x,
        y - v2.y,
        z - v2.z
    };
}

template <VectorType T>
Vector3<T> Vector3<T>::add(const Vector3& v2)
{
    return {
        x + v2.x,
        y + v2.y,
        z + v2.z
    };
}


template <VectorType T>
Vector4<float> Vector3<T>::toV4() const
{
    return {
        static_cast<float>(x),
        static_cast<float>(y),
        static_cast<float>(z),
        1.f
    };
}

//endregion

//region Vector2D
template <VectorType T>
Vector2<T> Vector2<T>::operator-(const Vector2& other) const
{
    return {
        x - other.x,
        y - other.y,
    };
}

template <VectorType T>
Vector2<T> Vector2<T>::operator+(const Vector2& other) const
{
    return {
        x + other.x,
        y + other.y,
    };
}

template <VectorType T>
Vector2<T>& Vector2<T>::operator+=(const Vector2& other)
{
    x += other.x;
    y += other.y;
    return *this;
}

template <VectorType T>
Vector2<T>& Vector2<T>::operator-=(const Vector2& other)
{
    x -= other.x;
    y -= other.y;
    return *this;
}
//endregion

//region Vector4D
template <VectorType T>
Vector4<T> Vector4<T>::operator-(const Vector4& other) const
{
    return {
        x - other.x,
        y - other.y,
        z - other.z,
        w - other.w
    };
}

template <VectorType T>
Vector4<T> Vector4<T>::operator+(const Vector4& other) const
{
    return {
        x + other.x,
        y + other.y,
        z + other.z,
        w + other.w
    };
}

// Here we can modify the object directly with += and -=
template <VectorType T>
Vector4<T>& Vector4<T>::operator+=(const Vector4& other)
{
    x += other.x;
    y += other.y;
    z += other.z;
    w += other.w;
    return *this;
}

template <VectorType T>
Vector4<T>& Vector4<T>::operator-=(const Vector4& other)
{
    x -= other.x;
    y -= other.y;
    z -= other.z;
    w -= other.w;
    return *this;
}

template <VectorType T>
Vector4<float> Vector4<T>::normalize() const
{
    const float magnitude = std::sqrt(
        static_cast<float>(x) * static_cast<float>(x) +
        static_cast<float>(y) * static_cast<float>(y) +
        static_cast<float>(z) * static_cast<float>(z) +
        static_cast<float>(w) * static_cast<float>(w)
    );

    if (magnitude < std::numeric_limits<float>::epsilon())
    {
        return {0.0f, 0.0f, 0.0f, 0.0f};
    }

    return {
        static_cast<float>(x) / magnitude,
        static_cast<float>(y) / magnitude,
        static_cast<float>(z) / magnitude,
        static_cast<float>(w) / magnitude
    };
}

template <VectorType T>
Vector4<float> Vector4<T>::normalizeXYZ() const
{
    const float magnitude = std::sqrt(
        static_cast<float>(x) * static_cast<float>(x) +
        static_cast<float>(y) * static_cast<float>(y) +
        static_cast<float>(z) * static_cast<float>(z)
    );

    if (magnitude < std::numeric_limits<float>::epsilon())
    {
        return {0.0f, 0.0f, 0.0f, static_cast<float>(w)};
    }

    return {
        static_cast<float>(x) / magnitude,
        static_cast<float>(y) / magnitude,
        static_cast<float>(z) / magnitude,
        static_cast<float>(w)
    };
}

template <VectorType T>
Vector3<float> Vector4<T>::toV3() const
{
    return {
        static_cast<float>(x),
        static_cast<float>(y),
        static_cast<float>(z)
    };
}

template <VectorType T>
Vector2<float> Vector4<T>::toV2() const
{
    return {
        static_cast<float>(x),
        static_cast<float>(y)
    };
}
//endregion

// Forcing template definitions
template struct Vector2<float>;
template struct Vector2<uint32_t>;
template struct Vector3<float>;
template struct Vector3<uint32_t>;
template struct Vector4<float>;
template struct Vector4<uint32_t>;
}
