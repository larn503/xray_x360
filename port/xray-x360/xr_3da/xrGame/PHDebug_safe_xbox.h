#pragma once

// Included only by the native diagnostic path and its component fixture.
namespace ph_debug_xbox {
inline bool copy(char* destination, size_t capacity, const char* source)
{
    if (!destination || !capacity) return false;
    if (!source) { destination[0] = 0; return false; }
    size_t i = 0;
    for (; i + 1 < capacity && source[i]; ++i) destination[i] = source[i];
    destination[i] = 0;
    return source[i] == 0;
}

inline bool format(char* destination, size_t capacity, const char* pattern, va_list args)
{
    if (!destination || !capacity) return false;
    destination[0] = 0;
    if (!pattern) return false;
    const int written = _vsnprintf(destination, capacity, pattern, args);
    destination[capacity - 1] = 0;
    return written >= 0 && size_t(written) < capacity;
}

template <class T> bool push(xr_vector<T*>& queue, T* item)
{
    if (!item) return false;
    if (queue.size() >= 500) {
        xr_delete(item);
        return false;
    }
    queue.push_back(item);
    return true;
}

template <class T> void clear(xr_vector<T*>& queue)
{
    typename xr_vector<T*>::iterator i = queue.begin();
    for (; i != queue.end(); ++i) xr_delete(*i);
    queue.clear();
}
}
