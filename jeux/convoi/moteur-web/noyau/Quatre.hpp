#pragma once
// Quatre cases d'herbe à la fois. Les masques gardent tous les bits des flottants,
// y compris leur signe. L'algorithme de balancement reste commun dans Herbe.cpp.
#include <bit>
#include <array>
#include <cstdint>
#include <cstring>

#if defined(_M_X64) || (defined(__x86_64__) && !defined(__clang__))
#include <emmintrin.h>

namespace sm {
struct Quatre {
    __m128 v;
    Quatre() : v(_mm_setzero_ps()) {}
    Quatre(__m128 x) : v(x) {}
    Quatre(float x) : v(_mm_set1_ps(x)) {}
    Quatre(float a, float b, float c, float d) : v(_mm_setr_ps(a,b,c,d)) {}
    float operator[](size_t i) const { return std::bit_cast<std::array<float, 4>>(v)[i]; }
    Quatre& operator+=(Quatre b) { v = _mm_add_ps(v,b.v); return *this; }
};
struct Vrai {
    __m128i v;
    Vrai() : v(_mm_setzero_si128()) {}
    Vrai(__m128i x) : v(x) {}
    Vrai(int x) : v(_mm_set1_epi32(x)) {}
    Vrai(int a, int b, int c, int d) : v(_mm_setr_epi32(a,b,c,d)) {}
    explicit Vrai(Quatre x) : v(_mm_castps_si128(x.v)) {}
    int32_t operator[](size_t i) const { return std::bit_cast<std::array<int32_t, 4>>(v)[i]; }
    Vrai& operator|=(Vrai b) { v = _mm_or_si128(v,b.v); return *this; }
};
inline Quatre operator+(Quatre a, Quatre b) { return _mm_add_ps(a.v, b.v); }
inline Quatre operator-(Quatre a, Quatre b) { return _mm_sub_ps(a.v, b.v); }
inline Quatre operator*(Quatre a, Quatre b) { return _mm_mul_ps(a.v, b.v); }
inline Quatre operator/(Quatre a, Quatre b) { return _mm_div_ps(a.v, b.v); }
inline Vrai operator<(Quatre a, Quatre b) { return _mm_castps_si128(_mm_cmplt_ps(a.v, b.v)); }
inline Vrai operator>(Quatre a, Quatre b) { return _mm_castps_si128(_mm_cmpgt_ps(a.v, b.v)); }
inline Vrai operator>=(Quatre a, Quatre b) { return _mm_castps_si128(_mm_cmpge_ps(a.v, b.v)); }
inline Vrai operator!=(Quatre a, Quatre b) { return _mm_castps_si128(_mm_cmpneq_ps(a.v, b.v)); }
inline Vrai operator~(Vrai a) { return _mm_xor_si128(a.v, _mm_set1_epi32(-1)); }
inline Vrai operator&(Vrai a, Vrai b) { return _mm_and_si128(a.v, b.v); }
inline Vrai operator|(Vrai a, Vrai b) { return _mm_or_si128(a.v, b.v); }
inline Vrai operator-(Vrai a, Vrai b) { return _mm_sub_epi32(a.v, b.v); }
inline Vrai operator!=(Vrai a, Vrai b) { return ~Vrai(_mm_cmpeq_epi32(a.v, b.v)); }

inline Quatre ou(Vrai masque, Quatre a, Quatre b) {
    const auto m = _mm_castsi128_ps(masque.v);
    return _mm_or_ps(_mm_and_ps(m, a.v), _mm_andnot_ps(m, b.v));
}
inline Quatre racines(Quatre a) { return _mm_sqrt_ps(a.v); }
inline Vrai plusGrands(Vrai a, Vrai b) {
    const auto m = _mm_cmpgt_epi32(a.v, b.v);
    return _mm_or_si128(_mm_and_si128(m, a.v), _mm_andnot_si128(m, b.v));
}
inline void entrelacer(int8_t* p, Vrai x, Vrai z) {
    const auto q = _mm_packs_epi32(_mm_unpacklo_epi32(x.v, z.v), _mm_unpackhi_epi32(x.v, z.v));
    _mm_storel_epi64(reinterpret_cast<__m128i*>(p), _mm_packs_epi16(q,q));
}
inline Quatre etendre(const int8_t* p) {
    int32_t q;
    std::memcpy(&q, p, sizeof q);
    const auto x = _mm_cvtsi32_si128(q);
    const auto xy = _mm_unpacklo_epi8(x, x);
    return _mm_cvtepi32_ps(_mm_srai_epi32(_mm_unpacklo_epi16(xy, xy), 24));
}
}
#else
namespace sm {
using Quatre = float __attribute__((vector_size(16)));
using Vrai = int32_t __attribute__((vector_size(16)));
inline Quatre ou(Vrai quand, Quatre a, Quatre b) { return Quatre((quand & Vrai(a)) | (~quand & Vrai(b))); }
inline Quatre racines(Quatre a) { return __builtin_elementwise_sqrt(a); }
inline Vrai plusGrands(Vrai a, Vrai b) { return __builtin_elementwise_max(a, b); }
inline void entrelacer(int8_t* p, Vrai x, Vrai z) {
    using Huit = int8_t __attribute__((vector_size(8)));
    const Huit q = __builtin_convertvector(__builtin_shufflevector(x, z, 0, 4, 1, 5, 2, 6, 3, 7), Huit);
    std::memcpy(p, &q, 8);
}
inline Quatre etendre(const int8_t* p) {
    using QuatreOctets = int8_t __attribute__((vector_size(4)));
    QuatreOctets q;
    std::memcpy(&q, p, 4);
    return __builtin_convertvector(q, Quatre);
}
}
#endif
