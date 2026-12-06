/* Finds text in a slice, with and without matching case. */

#include <stdio.h>

#include "slice.h"

int main(void)
{
    const struct Slice path = slice_construct0("/home/user/Notes.TXT");

    if (slice_starts_with_cstr(path, "/home/")) {
        printf("in a home directory\n");
    }

    if (slice_ends_with_ignore_case_cstr(path, ".txt")) {
        printf("a text file\n");
    }

    const struct OptionU64 index = slice_index_of_cstr(path, "user");
    if (index.some) {
        printf("user is at index %llu\n", (unsigned long long)index.value);
    }

    /* The result is the original text, in its original case. */
    const struct OptionSlice found = slice_find_ignore_case_cstr(path, "notes");
    if (found.some) {
        printf("found %.*s\n", (int)found.value.length, found.value.data);
    }

    return 0;
}
