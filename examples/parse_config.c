/* Reads key = value lines: split, trim, compare and convert. */

#include <stdio.h>

#include "slice.h"

int main(void)
{
    const struct Slice config = slice_construct0("host = example.com\n\n  port = 8080\nport = oops\n");

    struct SliceSplit lines = slice_split_remove_empty_cstr(config, "\n");
    struct OptionSlice line;
    while ((line = slice_split_next(&lines)).some) {
        struct SliceSplit parts = slice_splitn_cstr(line.value, "=", 2);
        const struct Slice key = slice_trim(slice_split_next(&parts).value);
        const struct Slice value = slice_trim(slice_split_next(&parts).value);

        if (!slice_equal_cstr(key, "port")) {
            printf("%.*s is %.*s\n", (int)key.length, key.data, (int)value.length, value.data);
            continue;
        }

        const struct OptionU16 port = slice_to_u16(value);
        if (port.some) {
            printf("port number %u\n", port.value);
        } else {
            printf("bad port: %.*s\n", (int)value.length, value.data);
        }
    }

    return 0;
}
