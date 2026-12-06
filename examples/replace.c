/* Replaces and removes text, into a new buffer and in place. */

#include <stdio.h>

#include "slice.h"

int main(void)
{
    /* Into a new buffer: the input is left alone. */
    const struct Slice input = slice_construct0("one two two");
    char output[32];
    const struct OptionSlice replaced = slice_replace_cstr(input, "two", "three", output, sizeof(output));
    if (replaced.some) {
        printf("%.*s\n", (int)replaced.value.length, replaced.value.data);
    }

    /* In place: the text must fit in the buffer's capacity. */
    char buffer[32] = "a-b-c";
    struct SliceMut text = slice_mut_construct(buffer, 5, sizeof(buffer));
    slice_remove_mut_cstr(&text, "-");
    printf("%.*s\n", (int)text.length, text.data);

    return 0;
}
