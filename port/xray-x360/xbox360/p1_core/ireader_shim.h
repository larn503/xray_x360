#ifndef XRAY_X360_P1_IREADER_SHIM_H
#define XRAY_X360_P1_IREADER_SHIM_H

// Only the declarations required to compile the original FS.h in P1.
// These stand-ins are not an xrCore platform layer or game implementation.
#include <xtl.h>
#include <assert.h>
#include <math.h>
#include <stack>
#include <string.h>
#include <stdlib.h>
#include <new>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned __int64 u64;
typedef signed char s8;
typedef signed short s16;
typedef signed int s32;
typedef signed __int64 s64;

#define IC __forceinline
#define XRCORE_API
#define VERIFY(value) assert(value)
#define R_ASSERT(value) assert(value)
#define R_ASSERT3(value, message, detail) assert(value)

template <typename T> class xr_stack : public std::stack<T> {};

struct shared_str {
    const char* text;
    shared_str() : text("") {}
    const char* operator*() const { return text; }
    unsigned int size() const { return static_cast<unsigned int>(strlen(text)); }
};

struct xr_string {
    const char* c_str() const { return ""; }
    unsigned int size() const { return 0; }
};

struct Fvector2 { float x, y; };
struct Fvector { float x, y, z; void mul(float scale) { x*=scale; y*=scale; z*=scale; } };
typedef Fvector Fvector3;
struct Fvector4 { float x, y, z, w; };
struct Fcolor { float r, g, b, a; };
struct Ivector2 { int x, y; };
struct Ivector3 { int x, y, z; };
struct Ivector4 { int x, y, z, w; };

inline size_t xr_strlen(const char* value) { return strlen(value); }
inline void xr_free(void* value) { free(value); }
template <typename T> inline T* xr_alloc(unsigned int count)
{ return static_cast<T*>(malloc(sizeof(T) * count)); }
inline int iFloor(float value) { return static_cast<int>(floorf(value)); }
inline float angle_normalize(float value) { return value; }
inline u16 pvCompress(const Fvector&) { return 0; }
inline void pvDecompress(Fvector& value, u16) { value.x=0; value.y=0; value.z=1; }

template <typename T>
inline T* xr_new(void* data, int size, int iterpos)
{
    return new T(data, size, iterpos);
}

template <typename T>
inline void xr_delete(T* value) { delete value; }

#define PI_MUL_2 6.2831853071795864769f
#define EPS_S 0.00001f

#endif
