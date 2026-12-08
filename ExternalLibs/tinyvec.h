#ifndef TINYVEC_H
#define TINYVEC_H

// Small C++98 vector/matrix library -- just enough for graphics use.
// Usage: typedef tinyvec::Vec3<float> vec3;
// Matrices are column-major: m[col][row], OpenGL layout.
// Angles are in radians.
// Caution: Vec4, Mat4 is SSE-friendly 16-byte aligned!
// If the heap guarantees less (32-bit MSVC), build with TINYVEC_ALIGN=0 or ensure aligned allocation!
//
// Config:
//   TINYVEC_SIMD  = TINYVEC_SIMD_NONE | _SSE | _NEON | _VECEXT  (default: autodetect)
//   TINYVEC_ALIGN = 0 | 1  (default 1)

#include <assert.h>
#include <math.h>
#include <string.h>
#include <stdlib.h> // size_t

#define TINYVEC_SIMD_NONE   0
#define TINYVEC_SIMD_SSE    1
#define TINYVEC_SIMD_NEON   2
#define TINYVEC_SIMD_VECEXT 3

#ifndef TINYVEC_SIMD
#  if defined(__SSE__) || defined(_M_X64) || defined(_M_AMD64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
#    define TINYVEC_SIMD TINYVEC_SIMD_SSE
#  elif defined(__ARM_NEON) || defined(__ARM_NEON__) || defined(_M_ARM64)
#    define TINYVEC_SIMD TINYVEC_SIMD_NEON
#  elif defined(__GNUC__)
#    define TINYVEC_SIMD TINYVEC_SIMD_VECEXT
#  else
#    define TINYVEC_SIMD TINYVEC_SIMD_NONE
#  endif
#endif

#ifndef TINYVEC_ALIGN
#  define TINYVEC_ALIGN 1
#endif

#if defined(_MSC_VER)
#  define TINYVEC_FORCEINLINE __forceinline
#  define TINYVEC_ALIGN16 __declspec(align(16))
#  define TINYVEC_ALIGNOF(T) __alignof(T)
#elif defined(__GNUC__)
#  define TINYVEC_FORCEINLINE inline __attribute__((always_inline))
#  define TINYVEC_ALIGN16 __attribute__((aligned(16)))
#  define TINYVEC_ALIGNOF(T) __alignof__(T)
#else
#  define TINYVEC_FORCEINLINE inline
#  define TINYVEC_ALIGN16
#endif

#if TINYVEC_SIMD == TINYVEC_SIMD_SSE
#  include <xmmintrin.h>
#elif TINYVEC_SIMD == TINYVEC_SIMD_NEON
#  if defined(_MSC_VER) && defined(_M_ARM64)
#    include <arm64_neon.h>
#  else
#    include <arm_neon.h>
#  endif
#  if defined(__aarch64__) || defined(_M_ARM64)
#    define TINYVEC_NEON64 1
#  else
#    define TINYVEC_NEON64 0
#  endif
#endif

namespace tinyvec {

enum NoInit { noinit };

template<typename T> struct Vec2;
template<typename T> struct Vec3;
template<typename T> struct Vec4;
template<typename T> struct Mat4;

namespace detail {

inline float  sqrt(float x)  { return ::sqrtf(x); }
inline double sqrt(double x) { return ::sqrt(x); }
inline float  sin(float x)   { return ::sinf(x); }
inline double sin(double x)  { return ::sin(x); }
inline float  cos(float x)   { return ::cosf(x); }
inline double cos(double x)  { return ::cos(x); }
inline float  tan(float x)   { return ::tanf(x); }
inline double tan(double x)  { return ::tan(x); }
template<typename T> inline T absval(T x) { return x < T(0) ? -x : x; }
template<typename T> inline T minval(T a, T b) { return b < a ? b : a; }
template<typename T> inline T maxval(T a, T b) { return a < b ? b : a; }

template<typename V, typename R> struct IfVec {};
template<typename T, typename R> struct IfVec<Vec2<T>, R> { typedef R type; };
template<typename T, typename R> struct IfVec<Vec3<T>, R> { typedef R type; };
template<typename T, typename R> struct IfVec<Vec4<T>, R> { typedef R type; };

} // namespace detail

template<typename T> TINYVEC_FORCEINLINE T radians(T deg) { return deg * T(0.017453292519943295769); }
template<typename T> TINYVEC_FORCEINLINE T degrees(T rad) { return rad * T(57.295779513082320877); }

// ---- SIMD backend: 4 floats -------------------------------------------------

#if TINYVEC_SIMD != TINYVEC_SIMD_NONE
namespace simd {

#if TINYVEC_SIMD == TINYVEC_SIMD_SSE

typedef __m128 f4;
TINYVEC_FORCEINLINE f4 loadu(const float *p) { return _mm_loadu_ps(p); }
TINYVEC_FORCEINLINE f4 loada(const float *p) { return _mm_load_ps(p); }
TINYVEC_FORCEINLINE void storea(float *p, f4 a) { _mm_store_ps(p, a); }
TINYVEC_FORCEINLINE void storeu(float *p, f4 a) { _mm_storeu_ps(p, a); }
TINYVEC_FORCEINLINE f4 set1(float s) { return _mm_set1_ps(s); }
TINYVEC_FORCEINLINE f4 add(f4 a, f4 b) { return _mm_add_ps(a, b); }
TINYVEC_FORCEINLINE f4 sub(f4 a, f4 b) { return _mm_sub_ps(a, b); }
TINYVEC_FORCEINLINE f4 mul(f4 a, f4 b) { return _mm_mul_ps(a, b); }
TINYVEC_FORCEINLINE f4 div(f4 a, f4 b) { return _mm_div_ps(a, b); }
TINYVEC_FORCEINLINE f4 min(f4 a, f4 b) { return _mm_min_ps(a, b); }
TINYVEC_FORCEINLINE f4 max(f4 a, f4 b) { return _mm_max_ps(a, b); }
TINYVEC_FORCEINLINE f4 sqrt(f4 a) { return _mm_sqrt_ps(a); }
TINYVEC_FORCEINLINE f4 neg(f4 a) { return _mm_xor_ps(a, _mm_set1_ps(-0.0f)); }
TINYVEC_FORCEINLINE f4 abs(f4 a) { return _mm_andnot_ps(_mm_set1_ps(-0.0f), a); }
template<int I> TINYVEC_FORCEINLINE f4 splat(f4 a) { return _mm_shuffle_ps(a, a, _MM_SHUFFLE(I, I, I, I)); }
TINYVEC_FORCEINLINE f4 hsum(f4 a)
{
    const f4 t = _mm_add_ps(a, _mm_shuffle_ps(a, a, _MM_SHUFFLE(2, 3, 0, 1)));
    return _mm_add_ps(t, _mm_shuffle_ps(t, t, _MM_SHUFFLE(1, 0, 3, 2)));
}
TINYVEC_FORCEINLINE float first(f4 a) { return _mm_cvtss_f32(a); }
TINYVEC_FORCEINLINE bool alleq(f4 a, f4 b) { return _mm_movemask_ps(_mm_cmpeq_ps(a, b)) == 0xF; }
TINYVEC_FORCEINLINE void transpose(f4& a, f4& b, f4& c, f4& d) { _MM_TRANSPOSE4_PS(a, b, c, d); }

#elif TINYVEC_SIMD == TINYVEC_SIMD_NEON

typedef float32x4_t f4;
TINYVEC_FORCEINLINE f4 loadu(const float *p) { return vld1q_f32(p); }
TINYVEC_FORCEINLINE f4 loada(const float *p) { return vld1q_f32(p); }
TINYVEC_FORCEINLINE void storea(float *p, f4 a) { vst1q_f32(p, a); }
TINYVEC_FORCEINLINE void storeu(float *p, f4 a) { vst1q_f32(p, a); }
TINYVEC_FORCEINLINE f4 set1(float s) { return vdupq_n_f32(s); }
TINYVEC_FORCEINLINE f4 add(f4 a, f4 b) { return vaddq_f32(a, b); }
TINYVEC_FORCEINLINE f4 sub(f4 a, f4 b) { return vsubq_f32(a, b); }
TINYVEC_FORCEINLINE f4 mul(f4 a, f4 b) { return vmulq_f32(a, b); }
TINYVEC_FORCEINLINE f4 min(f4 a, f4 b) { return vminq_f32(a, b); }
TINYVEC_FORCEINLINE f4 max(f4 a, f4 b) { return vmaxq_f32(a, b); }
TINYVEC_FORCEINLINE f4 neg(f4 a) { return vnegq_f32(a); }
TINYVEC_FORCEINLINE f4 abs(f4 a) { return vabsq_f32(a); }
TINYVEC_FORCEINLINE float first(f4 a) { return vgetq_lane_f32(a, 0); }
#if TINYVEC_NEON64
TINYVEC_FORCEINLINE f4 div(f4 a, f4 b) { return vdivq_f32(a, b); }
TINYVEC_FORCEINLINE f4 sqrt(f4 a) { return vsqrtq_f32(a); }
template<int I> TINYVEC_FORCEINLINE f4 splat(f4 a) { return vdupq_laneq_f32(a, I); }
TINYVEC_FORCEINLINE f4 hsum(f4 a) { return vdupq_n_f32(vaddvq_f32(a)); }
TINYVEC_FORCEINLINE bool alleq(f4 a, f4 b) { return vminvq_u32(vceqq_f32(a, b)) != 0; }
#else
// ARMv7 NEON has no exact divide/sqrt; do those per lane
TINYVEC_FORCEINLINE f4 div(f4 a, f4 b)
{
    float x[4], y[4];
    vst1q_f32(x, a); vst1q_f32(y, b);
    x[0] /= y[0]; x[1] /= y[1]; x[2] /= y[2]; x[3] /= y[3];
    return vld1q_f32(x);
}
TINYVEC_FORCEINLINE f4 sqrt(f4 a)
{
    float x[4];
    vst1q_f32(x, a);
    x[0] = sqrtf(x[0]); x[1] = sqrtf(x[1]); x[2] = sqrtf(x[2]); x[3] = sqrtf(x[3]);
    return vld1q_f32(x);
}
template<int I> TINYVEC_FORCEINLINE f4 splat(f4 a) { return vdupq_n_f32(vgetq_lane_f32(a, I)); }
TINYVEC_FORCEINLINE f4 hsum(f4 a)
{
    float32x2_t s = vadd_f32(vget_low_f32(a), vget_high_f32(a));
    s = vpadd_f32(s, s);
    return vcombine_f32(s, s);
}
TINYVEC_FORCEINLINE bool alleq(f4 a, f4 b)
{
    const uint32x4_t m = vceqq_f32(a, b);
    const uint32x2_t r = vand_u32(vget_low_u32(m), vget_high_u32(m));
    return (vget_lane_u32(r, 0) & vget_lane_u32(r, 1)) != 0;
}
#endif
TINYVEC_FORCEINLINE void transpose(f4& a, f4& b, f4& c, f4& d)
{
    const float32x4x2_t ab = vtrnq_f32(a, b);
    const float32x4x2_t cd = vtrnq_f32(c, d);
    a = vcombine_f32(vget_low_f32(ab.val[0]), vget_low_f32(cd.val[0]));
    b = vcombine_f32(vget_low_f32(ab.val[1]), vget_low_f32(cd.val[1]));
    c = vcombine_f32(vget_high_f32(ab.val[0]), vget_high_f32(cd.val[0]));
    d = vcombine_f32(vget_high_f32(ab.val[1]), vget_high_f32(cd.val[1]));
}

#elif TINYVEC_SIMD == TINYVEC_SIMD_VECEXT

typedef float f4 __attribute__((vector_size(16)));
TINYVEC_FORCEINLINE f4 loadu(const float *p) { f4 r; memcpy(&r, p, sizeof(r)); return r; }
TINYVEC_FORCEINLINE void storeu(float *p, f4 a) { memcpy(p, &a, sizeof(a)); }
TINYVEC_FORCEINLINE f4 loada(const float *p) { return loadu(p); }
TINYVEC_FORCEINLINE void storea(float *p, f4 a) { storeu(p, a); }
TINYVEC_FORCEINLINE f4 set1(float s) { f4 r = { s, s, s, s }; return r; }
TINYVEC_FORCEINLINE f4 add(f4 a, f4 b) { return a + b; }
TINYVEC_FORCEINLINE f4 sub(f4 a, f4 b) { return a - b; }
TINYVEC_FORCEINLINE f4 mul(f4 a, f4 b) { return a * b; }
TINYVEC_FORCEINLINE f4 div(f4 a, f4 b) { return a / b; }
TINYVEC_FORCEINLINE f4 neg(f4 a) { return -a; }
TINYVEC_FORCEINLINE f4 min(f4 a, f4 b)
{
    f4 r =
    {
        b[0] < a[0] ? b[0] : a[0],
        b[1] < a[1] ? b[1] : a[1],
        b[2] < a[2] ? b[2] : a[2],
        b[3] < a[3] ? b[3] : a[3]
    };
    return r;
}
TINYVEC_FORCEINLINE f4 max(f4 a, f4 b)
{
    f4 r =
    {
        a[0] < b[0] ? b[0] : a[0],
        a[1] < b[1] ? b[1] : a[1],
        a[2] < b[2] ? b[2] : a[2],
        a[3] < b[3] ? b[3] : a[3]
    };
    return r;
}
TINYVEC_FORCEINLINE f4 sqrt(f4 a) { f4 r = { sqrtf(a[0]), sqrtf(a[1]), sqrtf(a[2]), sqrtf(a[3]) }; return r; }
TINYVEC_FORCEINLINE f4 abs(f4 a) { f4 r = { fabsf(a[0]), fabsf(a[1]), fabsf(a[2]), fabsf(a[3]) }; return r; }
template<int I> TINYVEC_FORCEINLINE f4 splat(f4 a) { return set1(a[I]); }
TINYVEC_FORCEINLINE f4 hsum(f4 a) { return set1((a[0] + a[1]) + (a[2] + a[3])); }
TINYVEC_FORCEINLINE float first(f4 a) { return a[0]; }
TINYVEC_FORCEINLINE bool alleq(f4 a, f4 b) { return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3]; }

#endif

} // namespace simd
#endif // TINYVEC_SIMD != TINYVEC_SIMD_NONE

// ---- Types ------------------------------------------------------------------

template<typename T>
struct Vec2
{
    typedef T value_type;
    enum { N = 2 };

    T x, y;

    Vec2() { x = T(0); y = T(0); }
    Vec2(NoInit) {}
    explicit Vec2(T v) { x = v; y = v; }
    Vec2(T px, T py) { x = px; y = py; }
    template<typename U> explicit Vec2(const Vec2<U>& o) { x = T(o.x); y = T(o.y); }
    explicit Vec2(const Vec3<T>& o) { x = o.x; y = o.y; }

    T& operator[](size_t i) { assert(i < 2); return (&x)[i]; }
    const T& operator[](size_t i) const { assert(i < 2); return (&x)[i]; }
    T *ptr() { return &x; }
    const T *ptr() const { return &x; }
};

template<typename T>
struct Vec3
{
    typedef T value_type;
    enum { N = 3 };

    T x, y, z;

    Vec3() { x = T(0); y = T(0); z = T(0); }
    Vec3(NoInit) {}
    explicit Vec3(T v) { x = v; y = v; z = v; }
    Vec3(T px, T py, T pz) { x = px; y = py; z = pz; }
    Vec3(const Vec2<T>& v, T pz) { x = v.x; y = v.y; z = pz; }
    template<typename U> explicit Vec3(const Vec3<U>& o) { x = T(o.x); y = T(o.y); z = T(o.z); }
    explicit Vec3(const Vec4<T>& o) { x = o.x; y = o.y; z = o.z; }

    T& operator[](size_t i) { assert(i < 3); return (&x)[i]; }
    const T& operator[](size_t i) const { assert(i < 3); return (&x)[i]; }
    T *ptr() { return &x; }
    const T *ptr() const { return &x; }
    Vec2<T> xy() const { return Vec2<T>(x, y); }
};

template<typename T>
struct Vec4Storage
{
    T x, y, z, w;
};

#if TINYVEC_ALIGN
template<> struct TINYVEC_ALIGN16 Vec4Storage<float>
{
    float x, y, z, w;
};
#endif

template<typename T>
struct Vec4 : public Vec4Storage<T>
{
    typedef T value_type;
    enum { N = 4 };

    Vec4() { set(T(0), T(0), T(0), T(0)); }
    Vec4(NoInit) {}
    explicit Vec4(T v) { set(v, v, v, v); }
    Vec4(T px, T py, T pz, T pw) { set(px, py, pz, pw); }
    Vec4(const Vec3<T>& v, T pw) { set(v.x, v.y, v.z, pw); }
    Vec4(const Vec2<T>& v, T pz, T pw) { set(v.x, v.y, pz, pw); }
    template<typename U> explicit Vec4(const Vec4<U>& o) { set(T(o.x), T(o.y), T(o.z), T(o.w)); }

    T& operator[](size_t i) { assert(i < 4); return (&this->x)[i]; }
    const T& operator[](size_t i) const { assert(i < 4); return (&this->x)[i]; }
    T *ptr() { return &this->x; }
    const T *ptr() const { return &this->x; }
    Vec2<T> xy() const { return Vec2<T>(this->x, this->y); }
    Vec3<T> xyz() const { return Vec3<T>(this->x, this->y, this->z); }

private:
    void set(T px, T py, T pz, T pw) { this->x = px; this->y = py; this->z = pz; this->w = pw; }
};

// ---- Generic vector ops (Vec2/3/4 of any T) ---------------------------------

#define TINYVEC_IFVEC(R) typename detail::IfVec<V, R>::type
#define TINYVEC_ELEM typename detail::IfVec<V, typename V::value_type>::type
#define TINYVEC_FOR for (size_t i = 0; i < size_t(V::N); ++i)

#define TINYVEC_BINOP(op, opa) \
template<typename V> inline TINYVEC_IFVEC(V) operator op(const V& a, const V& b) \
    { V r(noinit); TINYVEC_FOR r[i] = typename V::value_type(a[i] op b[i]); return r; } \
template<typename V> inline TINYVEC_IFVEC(V) operator op(const V& a, TINYVEC_ELEM b) \
    { V r(noinit); TINYVEC_FOR r[i] = typename V::value_type(a[i] op b); return r; } \
template<typename V> inline TINYVEC_IFVEC(V) operator op(TINYVEC_ELEM a, const V& b) \
    { V r(noinit); TINYVEC_FOR r[i] = typename V::value_type(a op b[i]); return r; } \
template<typename V> inline TINYVEC_IFVEC(V&) operator opa(V& a, const V& b) \
    { TINYVEC_FOR a[i] opa b[i]; return a; } \
template<typename V> inline TINYVEC_IFVEC(V&) operator opa(V& a, TINYVEC_ELEM b) \
    { TINYVEC_FOR a[i] opa b; return a; }

TINYVEC_BINOP(+, +=)
TINYVEC_BINOP(-, -=)
TINYVEC_BINOP(*, *=)
TINYVEC_BINOP(/, /=)
#undef TINYVEC_BINOP

template<typename V> inline TINYVEC_IFVEC(V) operator-(const V& a)
    { V r(noinit); TINYVEC_FOR r[i] = -a[i]; return r; }
template<typename V> inline TINYVEC_IFVEC(bool) operator==(const V& a, const V& b)
    { TINYVEC_FOR if (!(a[i] == b[i])) return false; return true; }
template<typename V> inline TINYVEC_IFVEC(bool) operator!=(const V& a, const V& b)
    { return !(a == b); }

template<typename V> inline TINYVEC_ELEM dot(const V& a, const V& b)
    { typename V::value_type s = a[0] * b[0]; for (size_t i = 1; i < size_t(V::N); ++i) s += a[i] * b[i]; return s; }
template<typename V> inline TINYVEC_ELEM lengthsq(const V& a) { return dot(a, a); }
template<typename V> inline TINYVEC_ELEM length(const V& a) { return detail::sqrt(lengthsq(a)); }
template<typename V> inline TINYVEC_ELEM distancesq(const V& a, const V& b) { return lengthsq(b - a); }
template<typename V> inline TINYVEC_ELEM distance(const V& a, const V& b) { return length(b - a); }

// zero-length input gives a zero vector
template<typename V> inline TINYVEC_IFVEC(V) normalize(const V& a)
{
    const typename V::value_type d = lengthsq(a);
    return d ? a / detail::sqrt(d) : V();
}

// declared as (min)/(max) so windows.h macros don't break them
template<typename V> inline TINYVEC_IFVEC(V) (min)(const V& a, const V& b)
    { V r(noinit); TINYVEC_FOR r[i] = detail::minval(a[i], b[i]); return r; }
template<typename V> inline TINYVEC_IFVEC(V) (max)(const V& a, const V& b)
    { V r(noinit); TINYVEC_FOR r[i] = detail::maxval(a[i], b[i]); return r; }
template<typename V> inline TINYVEC_IFVEC(V) abs(const V& a)
    { V r(noinit); TINYVEC_FOR r[i] = detail::absval(a[i]); return r; }
template<typename V> inline TINYVEC_IFVEC(V) clamp(const V& a, const V& lo, const V& hi)
    { return (min)((max)(a, lo), hi); }
template<typename V> inline TINYVEC_IFVEC(V) lerp(const V& a, const V& b, TINYVEC_ELEM t)
    { return a + (b - a) * t; }

#undef TINYVEC_FOR
#undef TINYVEC_ELEM
#undef TINYVEC_IFVEC

template<typename T> inline Vec3<T> cross(const Vec3<T>& a, const Vec3<T>& b)
{
    return Vec3<T>(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

// ---- SIMD overloads for Vec4<float> (non-templates win over the generic ones) --

#if TINYVEC_SIMD != TINYVEC_SIMD_NONE
namespace detail {
#if TINYVEC_ALIGN
TINYVEC_FORCEINLINE simd::f4 load(const Vec4<float>& a) { return simd::loada(&a.x); }
TINYVEC_FORCEINLINE Vec4<float> make(simd::f4 x) { Vec4<float> r(noinit); simd::storea(&r.x, x); return r; }
TINYVEC_FORCEINLINE void store(Vec4<float>& a, simd::f4 x) { simd::storea(&a.x, x); }
#else
TINYVEC_FORCEINLINE simd::f4 load(const Vec4<float>& a) { return simd::loadu(&a.x); }
TINYVEC_FORCEINLINE Vec4<float> make(simd::f4 x) { Vec4<float> r(noinit); simd::storeu(&r.x, x); return r; }
TINYVEC_FORCEINLINE void store(Vec4<float>& a, simd::f4 x) { simd::storeu(&a.x, x); }
#endif
} // namespace detail

#define TINYVEC_SIMD_BINOP(op, opa, fn) \
TINYVEC_FORCEINLINE Vec4<float> operator op(const Vec4<float>& a, const Vec4<float>& b) \
    { return detail::make(simd::fn(detail::load(a), detail::load(b))); } \
TINYVEC_FORCEINLINE Vec4<float> operator op(const Vec4<float>& a, float b) \
    { return detail::make(simd::fn(detail::load(a), simd::set1(b))); } \
TINYVEC_FORCEINLINE Vec4<float> operator op(float a, const Vec4<float>& b) \
    { return detail::make(simd::fn(simd::set1(a), detail::load(b))); } \
TINYVEC_FORCEINLINE Vec4<float>& operator opa(Vec4<float>& a, const Vec4<float>& b) \
    { detail::store(a, simd::fn(detail::load(a), detail::load(b))); return a; } \
TINYVEC_FORCEINLINE Vec4<float>& operator opa(Vec4<float>& a, float b) \
    { detail::store(a, simd::fn(detail::load(a), simd::set1(b))); return a; }

TINYVEC_SIMD_BINOP(+, +=, add)
TINYVEC_SIMD_BINOP(-, -=, sub)
TINYVEC_SIMD_BINOP(*, *=, mul)
TINYVEC_SIMD_BINOP(/, /=, div)
#undef TINYVEC_SIMD_BINOP

TINYVEC_FORCEINLINE Vec4<float> operator-(const Vec4<float>& a) { return detail::make(simd::neg(detail::load(a))); }
TINYVEC_FORCEINLINE bool operator==(const Vec4<float>& a, const Vec4<float>& b) { return simd::alleq(detail::load(a), detail::load(b)); }
TINYVEC_FORCEINLINE bool operator!=(const Vec4<float>& a, const Vec4<float>& b) { return !(a == b); }

TINYVEC_FORCEINLINE float dot(const Vec4<float>& a, const Vec4<float>& b)
    { return simd::first(simd::hsum(simd::mul(detail::load(a), detail::load(b)))); }
TINYVEC_FORCEINLINE float lengthsq(const Vec4<float>& a) { return dot(a, a); }
TINYVEC_FORCEINLINE float length(const Vec4<float>& a) { return sqrtf(dot(a, a)); }

inline Vec4<float> normalize(const Vec4<float>& a)
{
    const simd::f4 v = detail::load(a);
    const simd::f4 d = simd::hsum(simd::mul(v, v));
    return simd::first(d) ? detail::make(simd::div(v, simd::sqrt(d))) : Vec4<float>();
}

TINYVEC_FORCEINLINE Vec4<float> (min)(const Vec4<float>& a, const Vec4<float>& b) { return detail::make(simd::min(detail::load(a), detail::load(b))); }
TINYVEC_FORCEINLINE Vec4<float> (max)(const Vec4<float>& a, const Vec4<float>& b) { return detail::make(simd::max(detail::load(a), detail::load(b))); }
TINYVEC_FORCEINLINE Vec4<float> abs(const Vec4<float>& a) { return detail::make(simd::abs(detail::load(a))); }
#endif // TINYVEC_SIMD != TINYVEC_SIMD_NONE

// ---- Mat4 -------------------------------------------------------------------

template<typename T>
struct Mat4
{
    typedef T value_type;

    Vec4<T> c0, c1, c2, c3; // columns

    Mat4()
        : c0(T(1), T(0), T(0), T(0)), c1(T(0), T(1), T(0), T(0))
        , c2(T(0), T(0), T(1), T(0)), c3(T(0), T(0), T(0), T(1))
        {}
    TINYVEC_FORCEINLINE Mat4(NoInit)
        : c0(noinit), c1(noinit), c2(noinit), c3(noinit)
        {}
    explicit Mat4(T d)
        : c0(d, T(0), T(0), T(0)), c1(T(0), d, T(0), T(0))
        , c2(T(0), T(0), d, T(0)), c3(T(0), T(0), T(0), d)
        {}
    Mat4(const Vec4<T>& a, const Vec4<T>& b, const Vec4<T>& c, const Vec4<T>& d)
        : c0(a), c1(b), c2(c), c3(d)
        {}
    explicit Mat4(const T *p) // 16 values, column-major
        : c0(p[0], p[1], p[2], p[3]), c1(p[4], p[5], p[6], p[7])
        , c2(p[8], p[9], p[10], p[11]), c3(p[12], p[13], p[14], p[15])
        {}
    template<typename U> explicit Mat4(const Mat4<U>& o)
        : c0(Vec4<T>(o.c0)), c1(Vec4<T>(o.c1)), c2(Vec4<T>(o.c2)), c3(Vec4<T>(o.c3))
        {}

    TINYVEC_FORCEINLINE Vec4<T>& operator[](size_t i) { assert(i < 4); return (&c0)[i]; }
    TINYVEC_FORCEINLINE const Vec4<T>& operator[](size_t i) const { assert(i < 4); return (&c0)[i]; }
    TINYVEC_FORCEINLINE T *ptr() { return &c0.x; }
    TINYVEC_FORCEINLINE const T *ptr() const { return &c0.x; }

    TINYVEC_FORCEINLINE Mat4& operator*=(const Mat4& o) { *this = *this * o; return *this; }

    // in place, same as m = tinyvec::f(m, ...)
    Mat4& translate(const Vec3<T>& v) { c3 += c0 * v.x + c1 * v.y + c2 * v.z; return *this; }
    Mat4& scale(const Vec3<T>& v) { c0 *= v.x; c1 *= v.y; c2 *= v.z; return *this; }
    Mat4& rotateZ(T angle)
    {
        const T c = detail::cos(angle), s = detail::sin(angle);
        const Vec4<T> a = c0;
        c0 = a * c + c1 * s;
        c1 = c1 * c - a * s;
        return *this;
    }
    inline Mat4& rotate(T angle, const Vec3<T>& axis);
};

template<typename T> inline Vec4<T> operator*(const Mat4<T>& m, const Vec4<T>& v)
{
    return m.c0 * v.x + m.c1 * v.y + m.c2 * v.z + m.c3 * v.w;
}

template<typename T> inline Mat4<T> operator*(const Mat4<T>& a, const Mat4<T>& b)
{
    return Mat4<T>(a * b.c0, a * b.c1, a * b.c2, a * b.c3);
}

template<typename T> inline bool operator==(const Mat4<T>& a, const Mat4<T>& b)
{
    return a.c0 == b.c0 && a.c1 == b.c1 && a.c2 == b.c2 && a.c3 == b.c3;
}
template<typename T> inline bool operator!=(const Mat4<T>& a, const Mat4<T>& b) { return !(a == b); }

template<typename T> inline Mat4<T> transpose(const Mat4<T>& m)
{
    return Mat4<T>(
        Vec4<T>(m.c0.x, m.c1.x, m.c2.x, m.c3.x),
        Vec4<T>(m.c0.y, m.c1.y, m.c2.y, m.c3.y),
        Vec4<T>(m.c0.z, m.c1.z, m.c2.z, m.c3.z),
        Vec4<T>(m.c0.w, m.c1.w, m.c2.w, m.c3.w));
}

#if TINYVEC_SIMD != TINYVEC_SIMD_NONE
TINYVEC_FORCEINLINE Vec4<float> operator*(const Mat4<float>& m, const Vec4<float>& v)
{
    using namespace detail;
    const simd::f4 x = load(v);
    simd::f4 r = simd::mul(load(m.c0), simd::splat<0>(x));
    r = simd::add(r, simd::mul(load(m.c1), simd::splat<1>(x)));
    r = simd::add(r, simd::mul(load(m.c2), simd::splat<2>(x)));
    r = simd::add(r, simd::mul(load(m.c3), simd::splat<3>(x)));
    return make(r);
}

inline Mat4<float> operator*(const Mat4<float>& a, const Mat4<float>& b)
{
    Mat4<float> r(noinit);
    r.c0 = a * b.c0;
    r.c1 = a * b.c1;
    r.c2 = a * b.c2;
    r.c3 = a * b.c3;
    return r;
}

#  if TINYVEC_SIMD != TINYVEC_SIMD_VECEXT
inline Mat4<float> transpose(const Mat4<float>& m)
{
    using namespace detail;
    simd::f4 a = load(m.c0), b = load(m.c1), c = load(m.c2), d = load(m.c3);
    simd::transpose(a, b, c, d);
    Mat4<float> r(noinit);
    store(r.c0, a); store(r.c1, b); store(r.c2, c); store(r.c3, d);
    return r;
}
#  endif
#endif

// ---- Transforms (post-multiplied like glm: translate(m, v) == m * translation(v)) --

template<typename T> inline Mat4<T> translation(const Vec3<T>& v)
{
    Mat4<T> r;
    r.c3 = Vec4<T>(v, T(1));
    return r;
}

template<typename T> inline Mat4<T> scaling(const Vec3<T>& v)
{
    return Mat4<T>(
        Vec4<T>(v.x, T(0), T(0), T(0)),
        Vec4<T>(T(0), v.y, T(0), T(0)),
        Vec4<T>(T(0), T(0), v.z, T(0)),
        Vec4<T>(T(0), T(0), T(0), T(1)));
}

template<typename T> inline Mat4<T> rotationZ(T angle)
{
    const T c = detail::cos(angle), s = detail::sin(angle);
    return Mat4<T>(
        Vec4<T>(c, s, T(0), T(0)),
        Vec4<T>(-s, c, T(0), T(0)),
        Vec4<T>(T(0), T(0), T(1), T(0)),
        Vec4<T>(T(0), T(0), T(0), T(1)));
}

template<typename T> inline Mat4<T> translate(const Mat4<T>& m, const Vec3<T>& v)
{
    Mat4<T> r(m);
    return r.translate(v);
}

template<typename T> inline Mat4<T> scale(const Mat4<T>& m, const Vec3<T>& v)
{
    Mat4<T> r(m);
    return r.scale(v);
}

template<typename T> inline Mat4<T> rotateZ(const Mat4<T>& m, typename Mat4<T>::value_type angle)
{
    Mat4<T> r(m);
    return r.rotateZ(angle);
}

template<typename T> inline Vec3<T> transformPoint(const Mat4<T>& m, const Vec3<T>& p)
{
    return (m.c0 * p.x + m.c1 * p.y + m.c2 * p.z + m.c3).xyz();
}

template<typename T> inline Vec3<T> transformDir(const Mat4<T>& m, const Vec3<T>& d)
{
    return (m.c0 * d.x + m.c1 * d.y + m.c2 * d.z).xyz();
}

// OpenGL conventions (right-handed, clip z in [-1, 1])

template<typename T>
inline Mat4<T> rotation(typename Vec3<T>::value_type angle, const Vec3<T>& axis)
{
    const T c = detail::cos(angle), s = detail::sin(angle);
    const Vec3<T> a = normalize(axis);
    const Vec3<T> t = a * (T(1) - c);
    return Mat4<T>(
        Vec4<T>(c + t.x * a.x, t.x * a.y + s * a.z, t.x * a.z - s * a.y, T(0)),
        Vec4<T>(t.y * a.x - s * a.z, c + t.y * a.y, t.y * a.z + s * a.x, T(0)),
        Vec4<T>(t.z * a.x + s * a.y, t.z * a.y - s * a.x, c + t.z * a.z, T(0)),
        Vec4<T>(T(0), T(0), T(0), T(1)));
}

template<typename T>
inline Mat4<T> rotate(const Mat4<T>& m, typename Mat4<T>::value_type angle, const Vec3<T>& axis)
{
    const Mat4<T> R = rotation(angle, axis);
    return Mat4<T>(
        m.c0 * R.c0.x + m.c1 * R.c0.y + m.c2 * R.c0.z,
        m.c0 * R.c1.x + m.c1 * R.c1.y + m.c2 * R.c1.z,
        m.c0 * R.c2.x + m.c1 * R.c2.y + m.c2 * R.c2.z,
        m.c3);
}

template<typename T>
inline Mat4<T>& Mat4<T>::rotate(T angle, const Vec3<T>& axis)
{
    *this = tinyvec::rotate(*this, angle, axis);
    return *this;
}

template<typename T>
inline Mat4<T> inverse(const Mat4<T>& mat) // asserts if singular
{
    const T *m = mat.ptr();
    T inv[16];

    inv[0]  =  m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4]  = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8]  =  m[4] * m[9]  * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9]  * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1]  = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5]  =  m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9]  = -m[0] * m[9]  * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] =  m[0] * m[9]  * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2]  =  m[1] * m[6]  * m[15] - m[1] * m[7]  * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7]  - m[13] * m[3] * m[6];
    inv[6]  = -m[0] * m[6]  * m[15] + m[0] * m[7]  * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7]  + m[12] * m[3] * m[6];
    inv[10] =  m[0] * m[5]  * m[15] - m[0] * m[7]  * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7]  - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5]  * m[14] + m[0] * m[6]  * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6]  + m[12] * m[2] * m[5];
    inv[3]  = -m[1] * m[6]  * m[11] + m[1] * m[7]  * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9]  * m[2] * m[7]  + m[9]  * m[3] * m[6];
    inv[7]  =  m[0] * m[6]  * m[11] - m[0] * m[7]  * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8]  * m[2] * m[7]  - m[8]  * m[3] * m[6];
    inv[11] = -m[0] * m[5]  * m[11] + m[0] * m[7]  * m[9]  + m[4] * m[1] * m[11] - m[4] * m[3] * m[9]  - m[8]  * m[1] * m[7]  + m[8]  * m[3] * m[5];
    inv[15] =  m[0] * m[5]  * m[10] - m[0] * m[6]  * m[9]  - m[4] * m[1] * m[10] + m[4] * m[2] * m[9]  + m[8]  * m[1] * m[6]  - m[8]  * m[2] * m[5];

    const T det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    assert(det != T(0));
    const T invdet = T(1) / det;
    for (size_t i = 0; i < 16; ++i)
        inv[i] *= invdet;
    return Mat4<T>(inv);
}

template<typename T>
inline Mat4<T> lookAt(const Vec3<T>& eye, const Vec3<T>& center, const Vec3<T>& up)
{
    const Vec3<T> f = normalize(center - eye);
    const Vec3<T> s = normalize(cross(f, up));
    const Vec3<T> u = cross(s, f);
    return Mat4<T>(
        Vec4<T>(s.x, u.x, -f.x, T(0)),
        Vec4<T>(s.y, u.y, -f.y, T(0)),
        Vec4<T>(s.z, u.z, -f.z, T(0)),
        Vec4<T>(-dot(s, eye), -dot(u, eye), dot(f, eye), T(1)));
}

template<typename T>
inline Mat4<T> perspective(T fovy, T aspect, T zn, T zf)
{
    assert(aspect != T(0) && zn != zf);
    const T f = T(1) / detail::tan(fovy / T(2));
    return Mat4<T>(
        Vec4<T>(f / aspect, T(0), T(0), T(0)),
        Vec4<T>(T(0), f, T(0), T(0)),
        Vec4<T>(T(0), T(0), (zf + zn) / (zn - zf), T(-1)),
        Vec4<T>(T(0), T(0), T(2) * zf * zn / (zn - zf), T(0)));
}

template<typename T>
inline Mat4<T> ortho(T left, T right, T bottom, T top, T zn, T zf)
{
    assert(left != right && bottom != top && zn != zf);
    return Mat4<T>(
        Vec4<T>(T(2) / (right - left), T(0), T(0), T(0)),
        Vec4<T>(T(0), T(2) / (top - bottom), T(0), T(0)),
        Vec4<T>(T(0), T(0), T(-2) / (zf - zn), T(0)),
        Vec4<T>(-(right + left) / (right - left), -(top + bottom) / (top - bottom), -(zf + zn) / (zf - zn), T(1)));
}

#define TINYVEC_STATIC_ASSERT(c, name) typedef char tinyvec_static_assert_##name[(c) ? 1 : -1]
TINYVEC_STATIC_ASSERT(sizeof(Vec2<float>) == 8, vec2_size);
TINYVEC_STATIC_ASSERT(sizeof(Vec3<float>) == 12, vec3_size);
TINYVEC_STATIC_ASSERT(sizeof(Vec4<float>) == 16, vec4_size);
TINYVEC_STATIC_ASSERT(sizeof(Mat4<float>) == 64, mat4_size);
TINYVEC_STATIC_ASSERT(sizeof(Mat4<double>) == 128, mat4d_size);
#if TINYVEC_ALIGN && defined(TINYVEC_ALIGNOF)
TINYVEC_STATIC_ASSERT(TINYVEC_ALIGNOF(Vec4<float>) == 16, vec4_align);
TINYVEC_STATIC_ASSERT(TINYVEC_ALIGNOF(Mat4<float>) == 16, mat4_align);
#endif
#undef TINYVEC_STATIC_ASSERT

} // namespace tinyvec

#endif // TINYVEC_H
