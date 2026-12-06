#ifndef _SLICE_H_
#define _SLICE_H_

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>

struct Slice
{
    const char* data;
    uint64_t length;
};

struct OptionSlice
{
    bool some;
    struct Slice value;
};

struct Slice slice_construct(const char* data, const uint64_t length)
{
    return (struct Slice){
        .data = data,
        .length = length
    };
}

struct Slice slice_construct_new_len(const struct Slice slice, const uint64_t new_length)
{
    return (struct Slice){
        .data = slice.data,
        .length = new_length
    };
}

struct Slice slice_slice(const struct Slice slice, const uint32_t index)
{
    assert(index <= slice.length);

    const uint32_t new_length = slice.length - index;
    return (struct Slice) {
        .data = &slice.data[index],
        .length = new_length
    };
}

void slicef(const struct Slice slice, char buffer[slice.length + 1])
{
    const void* _ = memcpy(buffer, slice.data, slice.length);
    buffer[slice.length] = '\0';
}



struct Slice slice_construct0(const char* data)
{
    return slice_construct(data, strlen(data));
}

void slice_construct_from_array0(const char* data[], const uint32_t count, struct Slice array[count])
{

    for (uint32_t i = 0; i < count; i++) {
        array[i] = slice_construct0(data[i]);
    }
}

struct OptionSlice option_slice_some(struct Slice value)
{
    return (struct OptionSlice) {
        .some = true,
        .value = value
    };
}

struct OptionSlice option_slice_none(void)
{
    return (struct OptionSlice) {
        .some = false,
        .value = (struct Slice){0}
    };
}

#endif
